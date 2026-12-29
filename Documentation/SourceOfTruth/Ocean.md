# Ocean

The ocean of the [planet prototype](../Brainstorm/PlanetLandscape.md#prototype): a violet, slightly glowing sea with real waves and moods. It notices a player who flies low and gets angry where it is disturbed. What comes next: [Alien Ocean plan](../Specifications/AlienOcean.md).

## Parts

| File | Job |
|---|---|
| `Ocean/OceanWaves` | Wave formula in C++ |
| `Ocean/OceanRockMap` | Distance from the water level to the nearest rock around the player |
| `Ocean/OceanMesh` | Builds the surface mesh |
| `Ocean/OceanSpheres` | Mood spheres and how they blend |
| `Ocean/OceanMindComponent` | Owns the spheres and the console commands. Created by `APlanetLandscape` |
| `Ocean/OceanBubble` | Timeline of the bubble: height, dome and ring at each moment |
| `Ocean/OceanBubbleComponent` | Draws and moves the bubble, and owns its console command. Created by `APlanetLandscape` |
| `Ocean/OceanSurfaceComponent` | Moves the mesh with the player and sends waves to the materials. Created by `APlanetLandscape` |
| `Shaders/Ocean.ush` | The same wave formula for the GPU, plus surface normals and the glow of each mood |
| `Shaders/OceanBubble.ush` | The soap bubble: skin, shape inside, and the pop of all kinds |
| `Shaders/OceanCoral.ush` | The coral bubble. Based on [a shader by Otavio Good](https://www.shadertoy.com/view/Mlf3R4), license CC0 |
| `Shaders/OceanCrystal.ush` | The crystal bubble. Our own code. It uses the skin and pop from `OceanBubble.ush` |
| `Shaders/OceanGemmarium.ush` | The gemmarium bubble. Based on [Gemmarium by Jaenam](https://x.com/Jaenam97/status/1994387530024718563), license [CC BY-NC-SA 4.0](https://creativecommons.org/licenses/by-nc-sa/4.0/). **No commercial use: remove it or get permission before selling the game** |
| `Content/Ocean/M_Ocean` | The sea from above. Single Layer Water |
| `Content/Ocean/M_OceanBelow` | The sea from below. Used while the camera is underwater |
| `Content/Ocean/M_OceanBubble` | All kinds of bubble. Unlit and translucent |

Unreal maps the project's `Shaders/` folder to `/Project` when it starts. The materials include `/Project/Ocean.ush`. After changing that file, run `recompileshaders material M_Ocean` and the same for `M_OceanBelow`. For `OceanBubble.ush`, `OceanCoral.ush`, `OceanCrystal.ush` and `OceanGemmarium.ush`, use `M_OceanBubble`. `recompileshaders changed` does not notice these files.

## Mood spheres

The sea is calm: slow, violet, 1 m swell. A mood exists only inside a sphere. A sphere has a position, a radius and three values from 0 to 1. It changes the water where it touches sea level, and its edge is soft.

| Value | Look |
|---|---|
| **Attention** (watching) | Waves flatten to 0.3 m. A teal ring, like an eye, lies inside the edge |
| **Agitation** (angry) | Steep waves up to 6 m, dark water, red pulses running outward |
| **Sync** | Parallel waves with bright lines that beat together |

| Sphere | Appears when | Radius | Time |
|---|---|---|---|
| **Player** (watching) | The player is lower than the radius | 200 m | Rises in 2 to 5 s, faster when lower or quicker. Falls in 20 s |
| **Event** (angry) | `ReportEvent(Position, Radius, Strength)` is called. Only the console command does this for now | Any | Rises in 3 s, falls in 60 s |
| **Spawned** | `SpawnSphere` or the console command | Any | Any |

- **Overlaps:** the same mood adds up, but never above 1. Anger pushes attention away.
- **Limit:** 16 spheres are active at once, the player's and the 15 nearest. Others wait and fade in when there is room.
- **Size:** the longest waves are almost 200 m, so an angry sphere needs a radius of about 150 m to look like a storm.
- Spheres stay in place after a full lap around the planet.
- A mood only changes wave height and sharpness. Length, direction and speed stay fixed, so waves do not jump.

These commands exist only while the planet is playing. New spheres appear where the camera looks.

| Command | Result |
|---|---|
| `SuperFlight.Ocean.Spawn angry 300 1 30` | Add a sphere: `watching`, `angry` or `sync`, then radius, strength and seconds. 0 seconds stays until cleared |
| `SuperFlight.Ocean.Event 1 300` | Report an event with this strength and radius |
| `SuperFlight.Ocean.Clear` | Remove all spheres except the player's |
| `SuperFlight.Ocean.Mood 0.2 0.8 0` | Lock attention, agitation and sync of the player's sphere. No numbers unlocks them |

Moods and spheres reach the shader in rows 3 to 5 of the wave texture. `SendWaves` writes them and `Ocean.ush` reads them. The blending is in both C++ and the shader. **Change both together.**

## Bubble

A first test of a rare event: a huge bubble rises from the sea, shows a strange moving shape and pops. For now only a console command starts it. There are four kinds, with the same timeline:

- **Soap:** a clear rainbow bubble with a turning shape inside.
- **Coral:** a smooth violet ball that bursts into swirling, coral-like blades, closes again and pops.
- **Crystal:** a glowing crystal ball with rainbow clouds and a small light above, and glass cubes below.
- **Gemmarium:** a clear ball with a moving light, clouds and long glassy gems. The darker a part is, the more transparent it is.

| Phase | Time | What happens |
|---|---|---|
| **Warning** | 2 s | A watching sphere appears |
| **Swell** | 2 s | The sea bulges into a 60 m dome |
| **Rise** | 4 s | A bubble with a 100 m radius leaves the water and climbs to 250 m |
| **Show** | 6 s | Soap: the shape inside turns and changes. Coral: the blades open and close. Crystal and gemmarium: the clouds flow and the inside turns |
| **Pop** | 0.5 s | The skin tears open, and a ring runs over the sea for 8 s |

- `SuperFlight.Ocean.Bubble coral 700 100` starts the coral 700 m ahead with a 100 m radius. Use `crystal` or `gemmarium` for those kinds, and `soap` or no name for the soap bubble. Without numbers: 1200 m, and the last radius used. If rock is in the way, it turns to the nearest direction with open water.
- **Touching the bubble pops it early.** It has no collision.
- Only one bubble exists at a time. A new command restarts it.
- All kinds are calculated per pixel, so the sphere mesh is only a frame to draw in. They get no shadows or Lumen light from the world.
- The coral opens at a fixed time, `CORAL_BLOOM_AGE` in `OceanCoral.ush`. **If the times above change, change it too.** Far away it uses fewer details, which keeps it cheap.
- The dome and the ring are in columns 5 and 6 of row 2 of the wave texture. They are also part of `GetWaterHeight`. **Change both together.**
- Sizes and times are on the `OceanBubble` component during Play; their defaults are in `OceanBubbleComponent.h`. Colors and brightness are parameters in `M_OceanBubble`; the rainbow colors of the crystal are in `OceanCrystal.ush`.
- It does not follow a jump of a full lap around the planet.

## Performance

GPU time of the water passes on an RTX 4080 SUPER, in a standalone 1600 × 900 window, measured on 2026-12-28:

| Active spheres | 15 m up | 600 m up |
|---|---|---|
| 0 | 0.42 ms | 0.45 ms |
| 1 | 0.43 ms | 0.46 ms |
| 8 | 0.50 ms | 0.56 ms |
| 16 | 0.60 ms | 0.66 ms |

The cost depends on the number of spheres, not on their size or overlap. On the CPU, updating 40 spheres takes about 0.5 µs, and one water height with 16 spheres about 2.3 µs.

The bubble alone, measured on 2026-12-29 in a Play window in the editor, drawn at 1063 × 1216. Distances are from the camera to the center of a bubble with a 100 m radius. Each value is the median of 7 frames:

| Kind | From 1200 m | From 400 m | From 115 m |
|---|---|---|---|
| Soap | 0.06 ms | 0.10 ms | 0.32 ms |
| Coral, open | 0.13 ms | 0.46 ms | 1.22 ms |
| Crystal | 0.07 ms | 0.15 ms | 0.51 ms |
| Gemmarium | 0.12 ms | 0.39 ms | 1.47 ms |

## Waves

- 18 Gerstner waves in four groups: swell, chop, sync (parallel waves, only in the sync mood) and ripples. Ripples are too short for the mesh and only change the lighting.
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
- **Mood:** player radius and times are on the `OceanMind` component. The wave shape of each mood is in the subcategories of **Ocean**.
- **Look:** `WatchingColor`, `AngryColor`, `SyncColor`, `Scattering`, `Absorption`, `Roughness`, `GlowColor`, `GlowStrength` and `GlowFocus` are parameters in `M_Ocean`; `DeepColor` and `WindowColor` in `M_OceanBelow`.

## Checking

- `SuperFlight.Debug.Ocean 1` shows the mood spheres and values, and draws points at `GetWaterHeight`. They must sit on the surface.
- Automated tests are under `SuperFlight.Ocean`.
