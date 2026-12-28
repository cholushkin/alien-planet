# Alien Ocean

> **Status:** steps 1 and 2 are built. Moods were first planned for the whole ocean; they now live in spheres. See [Ocean.md](../SourceOfTruth/Ocean.md). Step 1 also works in a packaged game; step 2 is not tested there yet. Steps 3 to 5 wait for approval.

An ocean that feels like one intelligent being. Its waves show its mood, and patterns on its surface react to the player and remember them. This combines options 1 and 2 from the [brainstorm](../Brainstorm/AlienOcean.md). All numbers are starting values to tune.

## Scope

| Included | Left out |
|---|---|
| Real waves with three moods | Rising shapes (brainstorm option 3) |
| Ripples, patterns and memory around the player | Swimming, buoyancy, damage from water |
| C++ function for the water height | Moods per hexagon |
| Console commands to test every reaction | Saving to disk: there is no save system yet |
| Simple view from below | Sound, spray and foam particles |

Explosions do not exist in the game yet. The ocean gets a function for them, and a console command calls it for now.

## Approved assets and module

1. **Two material assets** in `Content/Ocean/`: `M_Ocean` and `M_OceanBelow`. The current material is generated in code and works only in the editor. The new ones stay small: the real logic is in text shader files, so Git can show changes.
2. **A second C++ module**, `SuperFlightShaders`. Unreal needs modules with compute shaders to load earlier (`PostConfigInit`) than our game module does. Adding it requires closing the editor once for a full build. **Moved to step 3:** step 1 has no compute shaders, and Unreal finds the `Shaders/` folder without a module.

No extra Unreal plugins are needed.

## How it fits together

```text
player, events → mind (C++) → mood values ─┬→ waves ──────────────┬→ ocean material
                                           └→ pattern simulation ─┘
```

| New part | Location | Job |
|---|---|---|
| `UOceanMindComponent` | `Source/SuperFlight/Ocean/` | Holds the mood and receives events |
| `UOceanSurfaceComponent` | `Source/SuperFlight/Ocean/` | Mesh, wave values, material parameters |
| `FOceanWaves` | `Source/SuperFlight/Ocean/` | Wave formula in C++, for gameplay and tests |
| `SuperFlightShaders` | `Source/SuperFlightShaders/` | Runs the simulation on the GPU |
| Shader files | `Shaders/` | Wave formula, simulation, surface look |

`APlanetLandscape` creates both components in place of its flat plane. `Ocean/` must be added to `PublicIncludePaths`.

## The mind

Three values from 0 to 1. The brainstorm lists more; add them only if these work.

| Value | Rises when | Falls back in about |
|---|---|---|
| **Attention** | The player flies below 50 m; faster when lower or quicker | 20 s |
| **Agitation** | An explosion, or another strong event | 60 s |
| **Sync** | Only by command for now: the ocean "speaks" | 10 s |

Values rise over 2 to 5 seconds and never jump. Gameplay code uses two calls:

- `ReportEvent(Position, Radius, Strength)`: makes a ripple and raises agitation. Step 2 built it as an angry sphere; step 3 adds the ripple.
- `GetWaterHeight(Position)`: returns the height of the waves, without ripples.

All thresholds and times are `UPROPERTY(EditAnywhere)`.

## Waves

- **12 Gerstner waves** in three groups: long swell, sharp chop, and one group of parallel waves for Sync. Six more small ripples only change the lighting.
- **A mood only changes wave height and sharpness.** Length, direction and speed stay fixed, so waves never jump when the mood changes.
- **C++ calculates the start phase of each wave** every frame, in double precision, and sends it to the shader. Waves then stay exact far from the start point and match `GetWaterHeight`.
- **Total sharpness is limited**, so crests cannot fold over themselves.

| Mood | Largest wave height | Look |
|---|---|---|
| Calm | 1 m | Oily, slow, dark violet |
| Watching (attention) | 0.3 m near the player | Surface flattens, light gathers |
| Angry (agitation) | 6 m | Steep, dark, light pulses |

**Mesh.** Square rings around the camera, 128 cells wide. Cells are 2 m in the middle and double in each of 8 levels, to about 32 km, with a flat border to the horizon. That is about 200,000 triangles. Each level drops waves too short for its cells, and shading keeps the small detail.

**Near rock.** Waves must not rise through cave ceilings or beaches. A background task samples the [terrain field](../../Source/SuperFlight/Planet/PlanetField.h) at sea level into a 256 × 256 texture with 16 m cells. The field gives the approximate distance to rock in any direction, including ceilings, and wave height is limited to about half of it. `GetWaterHeight` uses the same limit.

## Patterns, ripples and memory

| Layer | Size | Contains |
|---|---|---|
| **Near** | 1024 × 1024 cells of 2 m, about 2 km | Ripples, small patterns (about 20 m), fresh trail |
| **Far** | 512 × 512 cells of 16 m, about 8 km | Large patterns (about 150 m) for the view from above |
| **Long memory** | One byte per 64 m, whole planet (576 × 576) | Where the player was and what happened there |

Near and far patterns are added together, so there is no visible switch between them. Expected memory is about 25 MB.

- **Ripples** use the wave equation at 40 m/s, in fixed steps of 1/60 s, at most 4 per frame. This is well inside the stable range for 2 m cells.
- **Patterns** use the Gray-Scott reaction-diffusion model. Calm gives slow spots, attention gives lines, agitation gives restless mazes.
- **The player** adds ripples and feeds the pattern below them when flying under 50 m. The effect fades with height.
- **The fresh trail** fades over 3 minutes. **Long memory** fades over 30 minutes, and makes patterns denser and brighter there.

**Moving with the player.** The simulation stays fixed to the world. Only cells entering at the edge are replaced, so nothing slides along with the player. New cells start from a pattern grown once at load, because growing one from zero is too slow to finish before the player arrives. The outer 10% fades out.

**Wrapping.** Near and far layers use the real position. Long memory uses the planet position, so a trail is still there after flying around the world. A jump larger than the layer, such as the full-lap test, resets both layers.

## Look

- `M_Ocean` uses **Single Layer Water** shading: color by depth and Lumen reflections. It must be opaque or masked, unlike the current translucent material.
- **Glow** follows the patterns and is limited, so rocks and arches stay readable.
- **Agitation** sends light pulses toward the player. **Sync** makes all glow beat together.
- `M_OceanBelow` is a simple surface for looking up from underwater.
- The underwater fog in `APlanetLandscape` switches at height 0 now. It must use `GetWaterHeight`.
- Colors are material parameters, so they can match the [sky experiments](../Brainstorm/AlienVisionPlanet.md).

## Console commands

They follow the existing `SuperFlight.Debug.*` commands.

| Command | Result |
|---|---|
| `SuperFlight.Ocean.Mood 0.2 0.8 0` | Lock attention, agitation and sync. No numbers unlocks them |
| `SuperFlight.Ocean.Event 1` | Trigger an event where the camera looks, with this strength |
| `SuperFlight.Ocean.Forget` | Clear trails and long memory |
| `SuperFlight.Debug.Ocean 1` | Show mood values and the simulation textures |

## Steps

Each step is playable. Stop and look before starting the next.

| Step | Build | Done when |
|---|---|---|
| **1. Real surface** | Mesh, 12 waves, both materials, rock limit | No holes or jumps from 0 to 600 m up; no water through the roof of a half-flooded cave; works in a packaged game |
| **2. Mind** | Mood values, three looks, commands | Someone can name each mood from 200 m up without being told |
| **3. Ripples and trail** | Shader module, near layer, `ReportEvent` | A low pass leaves a trail, and an event sends out a ring, also at 300 m/s |
| **4. Patterns** | Small and large patterns, player reaction | It seems to notice you; no empty areas at the edge at 300 m/s |
| **5. Long memory** | Planet memory grid | On a 2 × 2 planet, your trail is still there after a full lap |

**Step 4 is the main test of the idea.** If the ocean does not feel alive there, change the patterns before adding memory.

## Tests

Automated, next to the existing `SuperFlight.Planet` tests:

- Water height does not jump when the mood changes.
- Wave crests never fold, for any mood.
- Water height near rock stays within the limit.
- Long memory is the same after a full lap in X and Y.

C++ and the shader calculate waves separately, so they can drift apart. Check this by eye with debug points drawn at `GetWaterHeight`: they must sit on the surface.

## Performance target

At most **1.5 ms GPU and 0.2 ms CPU** per frame for the whole ocean, on the development PC at 1600 × 900. This is a goal. After step 1, in the editor with a window of about 1000 × 890, comparing with the ocean hidden: no measurable GPU cost near the water, and 1 to 2 ms from 600 m up, where water fills the screen. After step 2, measured with up to 16 mood spheres: [Ocean.md](../SourceOfTruth/Ocean.md#performance). Measure after every step. If it is too slow, first update the far layer less often, then shrink the near layer to 512 cells.

## Risks

| Risk | Answer |
|---|---|
| Narrow caves are smaller than the 16 m rock cells | Take the smallest distance in each cell. Use a finer texture if needed |
| Patterns die out or fill everything in some moods | Allow only tested value ranges and add a little new seed regularly |
| Patterns flicker from far away | Mipmaps, and fading small patterns with height |

## When done

Move the facts to `SourceOfTruth/`, update [ProjectOverview.md](../SourceOfTruth/ProjectOverview.md) with the new module and folders, correct the ocean section in [PlanetLandscape.md](../Brainstorm/PlanetLandscape.md#ocean), and delete this file.

## Open questions

These do not block steps 1 to 4:

- Does touching the water end the run? `GetWaterHeight` supports either answer.
- Is 30 minutes the right length for long memory, or should some events stay forever?
