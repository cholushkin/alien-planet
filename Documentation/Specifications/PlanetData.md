# Planet and Island System

> **Status:** approved on 2026-12-30. Step 1 is built, see [Planet.md](../SourceOfTruth/Planet.md). Start another step only when asked. New Unreal assets for this system are approved.

One system that describes islands, generates them, runs them during the game and remembers what happened to them.

**The planet is a grid of islands.** It provides the space, the ocean and the weather between them. Everything else belongs to an island: how it is generated, how it behaves, its data maps and its current state.

All numbers are starting values to tune.

## Main idea

Every piece of information belongs to one of four groups. **This is the most important rule of the system:**

| Group | What it is | Who changes it | When it changes | Lifetime |
|---|---|---|---|---|
| **1. Generation settings** | How to build the island: shape, size, caves, resource rules | Us, in the editor | The island must be generated again | Part of the game |
| **2. Runtime settings** | How the island behaves: wind strength, update rates | Us, in the editor | Works immediately, nothing is generated | Part of the game |
| **3. Generated data** | Terrain, data maps, places of objects | The generator, plus painted corrections | Only when group 1 changes | Can always be made again |
| **4. Runtime state** | Craters, collected objects, storms | The game | While playing | Session or saved to disk, see [Saving](#saving) |

```text
1. generation settings ─→ generator ─→ 3. generated data ─┐
                                                          ├─→ island in the game ─→ queries, overlay
2. runtime settings ──────────────────────────────────────┤
                             player, time ─→ 4. state ────┘
```

A setting is never in two groups. Runtime code never writes to groups 1 to 3.

## The planet

**Two numbers set the planet size: columns and rows of sectors.** We can change them at any time. The system is designed for 100 to 1,000 islands.

| Setting | Start with | Rule |
|---|---|---|
| Columns, rows | Not decided | The number of rows must be even |
| Sector width | 3,072 m | Must leave ocean between neighboring islands |
| Island radius | 700 to 1,000 m | |
| Island reach | 1,300 m | The farthest point an island may use, including noise and floating rocks. Must be less than half the sector width |
| World size | Follows from the sectors | Rounded to a multiple of the largest terrain chunk |
| View distance | Not decided | Below half the shortest world side |

With these sizes, 100 islands (10 × 10) cover about 31 × 27 km, and 1,000 islands about 98 × 85 km.

- **Adding columns or rows keeps existing islands.** Their seed comes from their column and row. Only planet-wide maps must be generated again.
- **Changing the sector or island size changes the islands themselves.** Avoid it after we start painting maps.

**Sectors are hexagons**, and every second row is shifted by half a sector. This is why an odd number of rows would not fit together at the planet edge. Rounding the world size makes the hexagons slightly irregular, which should not be noticeable.

The planet checks these rules when it starts and writes an error that says what to change.

**Wrapping:** the world is flat and repeats in both directions. The player is never moved; content is placed at its nearest copy. Distances and directions for maps, markers and objects always use the shortest wrapped path.

**IDs stay the same after any number of laps:**

| Thing | ID |
|---|---|
| Sector and its island | Column and row |
| Terrain chunk | Detail level and wrapped grid position |
| Placed object | Island, placement rule and number |
| Player creation | Its own unique ID |

**One fixed planet:** the final game always uses the same world seed. The seed plus a **generator version** always gives the same terrain. The version goes up whenever a code change moves the terrain.

## Defining islands

### Presets

An **island preset** is an asset we edit in Unreal, with two clearly separated sections:

| Generation (group 1) | Runtime (group 2) |
|---|---|
| Radius, height, how twisted it is | Temperature offset, wind strength |
| List of shape modifiers | Update rate and strength of each simulation |
| Colors | |
| Resource and object placement rules | |

Most generation values are a **range**, such as a smallest and largest radius. The island seed picks a value inside it, so one preset gives many different islands.

**Shape modifiers** are a list we can add to, remove from and reorder. Each works on the result of the one before:

| Modifier | Effect |
|---|---|
| Base | Main land mass: outline, size and elevation |
| Arches, Spires, Floating formations | Add shapes |
| Overhangs | Push the upper part of slopes outward |
| Caves | Cut tunnels and chambers, above and below water |

Each modifier is a C++ type with its own values. A new kind of shape needs code. A new kind of island needs only a preset.

### Which island goes where

One **planet definition** asset contains the world seed, columns, rows, sea level, planet-wide weather, and the presets with their chance to appear. It also has a list of exceptions:

| Sector | Preset | Seed |
|---|---|---|
| 1, 1 | StartIsland | automatic |
| 5, 9 | TallSpires | 4711 |

All other sectors get a preset and a seed from the world seed. If an island looks bad, give it another seed. If it must be special, give it its own preset.

When the planet starts, each sector turns its preset, ranges and seed into one **island definition** with final numbers. It is plain C++ and never changes, so background tasks can read it safely.

### Islands must not depend on each other

Each island uses **noise from its own seed, measured from its own center**.

- An island can be changed, tested and generated alone. A new seed for one island changes no other island.
- Its noise does not have to repeat at the planet edge, because the island ends before its sector border. Only the seabed noise must wrap.

## Terrain

Terrain is a density field: negative is rock, positive is air or water. Marching cubes turns it into triangles.

```text
seabed → island modifiers → terrain edits → density at any point
```

**There is one function for this, and everything uses it:** meshes, collision, ocean, object placement and gameplay. Otherwise they would disagree after the first explosion.

### Chunks and sectors are separate

Chunks are cubes of voxels on one planet-wide grid that ignores sectors. Streaming depends only on distance to the player. An edit can therefore cross a chunk, a sector or the planet edge without special code.

- **Detail levels:** every level doubles the voxel size and keeps the number of voxels per chunk. A chunk then covers twice the width at the same cost. Voxel size, number of levels and their distances are settings.
- **Only the finest level has collision.**
- **Chunks without a surface get no mesh.** This check must include terrain edits, or terrain added in the air would stay invisible.
- **Transvoxel**, an extension of marching cubes, adds connecting triangles between detail levels, so no cracks appear.
- **Generation and mesh building run in the background.** Applying the results has a time limit per frame, which is a setting.

### Terrain edits

An edit is a shape with a position, size, strength and type: remove, add, erode, inflate or smooth.

1. Find all touched chunks. Include a border of one voxel, because neighbors use it for their surface and lighting.
2. Copy their voxels, change the copies and mark them as **pending**.
3. Build meshes and collision from the pending voxels in the background.
4. When all touched chunks near the player are ready, replace everything in one frame: visible mesh, collision and the answers of the density function. They can never disagree.
5. Then update distant detail levels, the ocean and objects around the edit.

- **Only edited chunks store voxels.** With 32 voxels per side and 2 bytes each, a chunk needs 64 KB, so 1,000 edited chunks need about 64 MB before compression. Chunks with old edits are compressed when the player is far away.
- **Unloading a chunk removes its mesh, not its edits.** They are still there after a full lap.
- **Distant levels read the edited voxels**, so a large crater stays visible from another island. Craters smaller than a distant voxel disappear there, like any small detail.
- **Several edits in one place** wait for each other in order. A mesh built from old voxels is thrown away.

### Built for 500 m/s

**The system is built for a maximum flight speed of 500 m/s, everywhere, also near rock.** Slower flight then works without changes. Gameplay may limit the speed later, for example near islands, but this system must not depend on such a limit.

| At 500 m/s | Result |
|---|---|
| One frame at 60 frames per second | 8 m |
| Crossing a 2 km island | 4 s |
| Crossing one sector | 6 s |

**Loading ahead.** Collision must be ready before the player arrives:

```text
distance = speed × preparation time + safety margin
```

With a preparation time of 1 s, that is 500 m plus the margin. The preparation time must be measured. Every 0.1 s saved there means 50 m less to load.

- **Load a corridor, not a full circle.** The long distance is only needed in the flight direction. To the sides and behind, the safety margin is enough. The corridor gets wider with distance, because the player can turn.
- **Order of work:** collision in the corridor first, then nearby visible terrain, then distant terrain. Chunks that the player has already passed are cancelled.
- **Slow flight loads less**, because the distance follows the current speed. When the player accelerates, the corridor must grow before the speed does, so it uses the speed they can reach within the preparation time.

**Moving 8 m per frame** can jump over thin rock. The movement must check the whole path of a frame, not only its end.

**If collision is still late**, the density function takes over: it checks the path and stops the player at the rock. It needs no mesh and is always available. This is a safety net, and the debug view counts how often it is used.

**Everything else must keep up too.** Island maps, objects and player creations load early enough by the same formula. An island becomes active about 6 s before the player reaches its center, and must be ready before they reach its coast.

### Sea level and ocean

- **Sea level is a setting of the planet.** Terrain, ocean, fog, maps and placement rules all read this one value. Heights in presets are measured from it. It is a generation setting and cannot change during play.
- Terrain continues below the water and can be explored. Caves below sea level are always full of water. There is no water simulation.
- **The ocean asks the terrain where rock is**, to limit waves at beaches and under cave ceilings. It asks again when the player moves, and after every edit that changes rock near the water surface.

### Material

Generated meshes have no texture coordinates. The terrain material therefore uses colors stored in the mesh, height and the direction of the surface. It is a normal material asset, so it also works in packaged builds.

## Island lifecycle

An island is always in one of three states, depending on the distance to its center:

| State | Distance | Loaded | Running |
|---|---|---|---|
| **Sleeping** | Beyond the view distance | Definition, small maps, stored state | Nothing |
| **Visible** | Up to the view distance | + landmarks | Nothing |
| **Active** | Up to about one sector width | + full maps, small objects near the player | Simulations and events |

To avoid constant switching at a border, an island leaves a state 10% farther away than it enters it. Terrain chunks follow their own distances and do not wait for these states.

```text
Sleeping → Visible → Active → Visible → Sleeping
                       │
                       ├─ on start: load maps, catch up on missed time, place objects
                       └─ on stop:  keep state in memory, remove objects and full maps
```

**Catching up:** a sleeping island is not simulated. When it becomes active, it runs its missed updates in the background, at most 200. After a long absence the result is therefore not exact, but the island has clearly changed. The cost then depends on the few active islands, not on the size of the planet.

**Generating again while playing:** `SuperFlight.Island.Generate` reads the preset again, rebuilds only the island below the player, and removes its craters and other state. Changing a runtime setting does not need this.

## Data layers

A **layer** gives a value for any position: wind, temperature, amount of crystals. Layers can be combined, and each can be shown as an overlay.

### Planet layers and island layers

| | Planet layer | Island layer |
|---|---|---|
| Covers | Everything, wraps around | One sector, measured from the island center |
| Used for | Things that cross the ocean: climate, main wind, storms | Things that belong to an island: resources, slopes, local heat |
| Runs | Always | Only while the island is active |

Both can be part of the same value. The temperature at a point is the planet climate, plus the offset of the island, plus the effect of height.

**Island values fade out before the sector border.** They have full strength up to the [island reach](#the-planet) and reach zero at half the sector width, which is the nearest border. The strip between island reach and border is where they fade. Two islands therefore never meet with different values, and there is no visible line in the ocean.

All islands have the same list of layers, with the same names and units. Only their settings and data differ. If an island has no crystals, its value is 0.

### Kinds of layers

| | Kind | Value comes from | Changes | Group |
|---|---|---|---|---|
| **Static** | Map | A generated file, or calculated from the terrain | Never | 3 |
| **Dynamic** | Simulated | A grid that starts from a map | By itself, at its own update rate | 4 |
| **Dynamic** | Scrolling | A small repeated pattern that moves | Every frame | 4 |
| **Dynamic** | Depletion | A grayscale texture that the game writes to | When the player collects something | 4 |
| **Combined** | Formula | C++ code that reads other layers | When its inputs change | – |

**Simulated layers** have a rule that calculates the next state from the current one, the neighboring cells and other layers.

- The update rate is a runtime setting. Work is spread over frames.
- Readers get a smooth blend between the last two states, so values do not jump. They are up to two updates old.
- Planet grids wrap at the edge. Island grids end in the ocean.
- Rules read only the previous state, so wind can move a storm that makes the wind stronger.

**Scrolling patterns** cover the whole planet. Their repeat size is rounded so that a whole number fits.

**Formulas** list the layers they read. These must already exist, so formulas cannot read each other in a circle:

```cpp
Data.AddFormula("felt_temperature", { "temperature", "wind" }, [Chill](const FPlanetInputs& In)
{
	return In[0] - Chill * In[1];
});
```

### First layers

| Layer | Scope | Kind | How |
|---|---|---|---|
| `height`, `slope`, `shore` | Island | Map | From the generated terrain |
| `climate` | Planet | Map | Wide regions of cold and warm |
| `gusts` | Planet | Scrolling | Moves with the main wind |
| `storm` | Planet | Simulated, 1 s | Moves with the wind, grows over warm water, fades over land |
| `wind` | Both | Formula | Main direction × gusts × island strength, stronger in storms and higher up |
| `temperature` | Both | Formula | Climate + island offset, colder higher up and in storms |
| `felt_temperature` | Both | Formula | Temperature and wind |
| `crystal.density` | Island | Map | From the resource map |
| `crystal.depletion` | Island | Depletion | Share already taken: 0 is full, 1 is empty |
| `crystal.left` | Island | Formula | `density × (1 − depletion)` |
| `algae.density` | Island | Simulated, 10 s | Spreads in warm water, dies in cold water |

"Crystal", "algae" and "storm" are only examples.

## Generator tool

We run it while developing. Players never do; its files are part of the game.

| Command | Result |
|---|---|
| `SuperFlight.Data.Generate` | Make missing and outdated maps, for the planet and all islands |
| `SuperFlight.Data.Generate 5 9` | Make the maps of the island in column 5, row 9 |
| `SuperFlight.Data.Reload` | Read files again after painting |

```text
Content/PlanetData/
  Generated/Planet/climate.png
  Generated/Island_05_09/Resources.png       written by the tool, do not edit
  Generated/Island_05_09/Guide.png           picture of the island, to paint over
  Painted/Island_05_09/Resources.png         optional, transparent, painted by us
```

- **Generated and painted files are separate**, so generating again never destroys hand work. Where the painted file is not transparent, it replaces the generated value.
- An island map is a square around the center that covers the whole sector, with 512 × 512 pixels. In a sector 3 km wide, one pixel is about 7 m.
- Planet maps are set in **meters per pixel**, for example 100 m for climate. A larger planet then gets a larger map with the same detail. The value is rounded so that a whole number of pixels fits the planet.
- **Only maps we need to keep are saved**, such as resources and painted corrections. Height, slope and coast distance are calculated again when an island becomes active. This matters for disk space: 1,000 islands with all maps would need about 2.5 GB before compression.
- Values are 16-bit gray PNG files, resources are a color PNG.
- **A 64 × 64 copy of every island map stays in memory**, 4 KB each, or 4 MB per layer for 1,000 islands. Questions about a sleeping island and the planet overview use it.

**Outdated maps:** each island folder stores a fingerprint of its generation settings, seed and generator version. The game compares it at start and lists the islands that need new maps. Changing one preset therefore affects only the islands that use it. Painted corrections must be checked by hand when an island changes shape.

A small test planet, for example 2 × 2 sectors, makes wrapping errors visible quickly. It ignores the files and generates its maps in memory.

## Resources and objects

Rocks, plants, props, towers, landmarks and resources are all placed by the same system. A preset contains a list of **placement rules**:

| Setting | Example |
|---|---|
| What to place | Crystal |
| Height above water, steepest slope | 50 to 400 m, 40° |
| Patch size and covered area | 300 m, 20% |
| Amount | 12 per hectare |
| Size class | Small: near the player. Landmark: visible from far away |

- **For resources, the rule first makes the resource map.** Color selects the resource, brightness is the density, black is nothing. We can then paint over it. Where two resources want the same spot, the stronger one wins.
- When loading, the picture is split into one density map per resource, so blending never mixes two colors into a wrong third one. A warning reports painted pixels that match no color.
- **Rocks, plants, towers and landmarks** get their places from the island seed, so they are always the same. If one is removed, its ID is remembered for this session.
- **Resources** get new places again and again, as described below.

**After a terrain edit**, only objects near the edit are checked, using the density function. An object without ground is removed or falls.

### Resource depletion

Each island has **one grayscale texture for each resource**. It stores how much is already taken in each area:

| Color | Meaning |
|---|---|
| Black | Full: nothing was taken |
| Gray | Partly depleted |
| White | Empty |

One pixel is one area of 64 × 64 m, so a texture has 56 × 56 pixels. The depletion texture only says which share is gone. The resource map says how much there was at the start:

```text
capacity  = average density of the area × amount per hectare × 0.41 ha
remaining = capacity × (1 − depletion)
```

**Collecting** an object makes its area lighter by `1 / capacity`, up to white. In an area with capacity for 5 crystals, each crystal adds 20%.

**Sleeping in the capsule** places the resources again:

1. Remove all resource objects that are left.
2. Calculate the remaining amount of each area.
3. Place that many objects at new random positions **inside the same area**, where height, slope and ground allow it. This includes ground changed by terrain edits.

- **Depletion is permanent.** Nothing makes a texture darker again. Sleeping only moves what is left, and a white area stays empty forever.
- Active islands do this during the sleep. All others do it when they become active, so the size of the planet does not matter.
- **Exact positions are never saved.** Loading a saved game places resources in the same way as sleeping.
- Until the next sleep, the game remembers in memory which objects were collected. Flying away and back therefore does not move or restore anything.
- Areas rarely hold a whole number of objects. The rest is a chance: 2.3 means two objects and a 30% chance of a third.
- If an area has no suitable ground left, nothing appears there, but its amount is kept.

**Why 64 m:** an area should hold several objects. In much smaller areas, one crystal would already use up everything, and new positions would hardly differ from the old ones.

**Disk space:** with 16 bits per pixel, a texture needs about 6 KB. Only textures of islands where the player collected something are saved. Even 1,000 islands with five resources each need only about 31 MB before compression.

Resources without objects, such as algae on the water, use the same texture. `Consume` takes an amount from an area and returns how much was really there.

## Player creations

Players can create geometry. **How they create it is outside this document.** This system only has to store, stream and show the result.

A creation consists of **mesh chunks** placed somewhere in space. It is not a terrain edit: it has its own meshes and does not change the density field.

- **Streaming:** each mesh chunk loads and unloads by its own distance to the player, in the background, with the same time limit per frame as terrain. It does not wait for the state of an island, because a creation can also be above the ocean.
- **Detail levels:** a mesh chunk can have several versions with less detail. The system picks one by distance. Who makes these versions is decided together with the creation tool.
- **Collision:** only near the player, and ready before they arrive, by the same formula as terrain.
- **Wrapping:** each mesh chunk appears at its copy nearest to the player.

| Saved | Reason |
|---|---|
| ID and format version | Old saves can still be read later |
| Sector, and position relative to its center | The same place after any number of laps |
| Rotation and scale | |
| Mesh chunks with their detail levels and materials | The geometry itself |

**Creations never move.** Terrain edits are gone after a restart, so a creation that stood on added ground then floats in the air. This is intended. In the same way, one that stood in a dug hole is then inside rock.

## Saving

**The game is saved when the player sleeps in the capsule**, and only then. Whatever happened after the last sleep is lost when the game closes.

| What | Unload and full lap | Restart the game |
|---|---|---|
| Presets, planet definition, maps | Stay | Stay, they are part of the game |
| Terrain edits | Stay | **Gone** |
| Player creations | Stay | **Stay**, saved to disk |
| Depletion textures | Stay | **Stay**, saved to disk |
| Positions of resources | Stay until the next sleep | New positions, same amounts |
| Removed rocks and plants, simulations | Stay | Gone (assumed) |

## Using it in code

```cpp
UPlanetSubsystem* Planet = GetWorld()->GetSubsystem<UPlanetSubsystem>();

FIslandId Island = Planet->FindIsland(Position);
double Rock = Planet->SampleTerrain(Position);
double Heat = Planet->GetValue("felt_temperature", Position);
FVector Wind = Planet->GetVector("wind", Position);

Planet->EditTerrain({ ETerrainEdit::Remove, Position, Radius, Strength });
double Taken = Planet->Consume("algae", Position, 1.0);
```

- Positions are in **meters** and can be real or wrapped.
- An unknown layer returns 0 and writes one warning.
- **Threads:** background tasks may read definitions, static maps and a fixed copy of the terrain edits. Everything else is for the game thread only.

## Debugging

| Command | Result |
|---|---|
| `SuperFlight.Debug.Layer temperature wind` | Temperature as color, wind as arrows, on the map and in the world. No names turns it off |
| `SuperFlight.Debug.LayerHeight 300` | Show values at this height. No number uses the player's height |
| `SuperFlight.Debug.Islands 1` | State, preset, seed, number of edits and memory of each island |
| `SuperFlight.Debug.Streaming 1` | The corridor, preparation times, waiting chunks, and how often collision was late |
| `SuperFlight.Data.List` | All layers with kind, unit, inputs, update rate and cost |
| `SuperFlight.Data.Probe 1` | All values where the camera looks, as text |
| `SuperFlight.Data.Consume algae 50` | Use up a resource where the camera looks |
| `SuperFlight.Data.Sleep` | Place all resources again, as sleeping in the capsule does |
| `SuperFlight.Data.Speed 10` | Run dynamic layers 10 times faster |
| `SuperFlight.Island.Generate` | Generate the island below the player again |
| `SuperFlight.Island.Reset` | Remove all runtime state of this island |
| `SuperFlight.Terrain.Edit remove 20` | Edit the terrain where the camera looks, with a 20 m radius |

**C++ calculates the overlay and sends it as a texture**, 4 times per second: 256 × 256 pixels for the planet map, and the same for 4 × 4 km around the player. It works for every layer and shows exactly what gameplay gets, without a second formula in a shader.

## Parts

| Part | Job |
|---|---|
| `UPlanetDefinition`, `UIslandPreset` | Assets with settings (groups 1 and 2) |
| `FIslandDefinition` | Final numbers of one island |
| `FIslandTerrain` | Terrain of one island, from its definition |
| `FPlanetTerrain` | Seabed + islands + edits. The one density function |
| `FTerrainStreaming` | Chunks, detail levels, collision |
| `FIslandRuntime` | State and lifecycle of one island (group 4) |
| `FPlanetData`, `FPlanetLayer` | Data layers |
| `FPlanetDataGenerator` | Makes map files (group 3) |
| `FPlanetObjects` | Places objects and resources |
| `FResourceDepletion` | Depletion textures and their save file |
| `FPlanetCreations` | Streams and saves the mesh chunks of players |
| `UPlanetSubsystem` | Access for gameplay, console commands |

- The logic is plain C++, so tests need no world.
- **Why assets for presets:** they have ranges, colors and lists of modifiers, which are hard to write in an `.ini` file. Git cannot show their changes, so the generator also writes the final numbers of all islands to a text file.
- **Why PNG files for maps:** the tool can write them, any paint program can open them, and Unreal can load them directly for the CPU. `Content/PlanetData/` must be added to **Additional Non-Asset Directories to Package**. If the editor offers to import the files, decline.

## Steps

Each step can be tried in the game before the next one starts.

| Step | Build | Done when |
|---|---|---|
| **1. One island** (done) | Preset, modifiers, density function, one detail level, terrain material | Changing the preset and running `Island.Generate` changes the island. It is visible in a packaged build |
| **2. Planet** | Planet definition, sectors, wrapping, streaming, detail levels, loading ahead by speed, sea level | You can fly a full lap at 500 m/s, also low over islands and through arches, without a jump, a crack or late collision |
| **3. Data maps** | Layers, generator, painting, overlay on the map | The maps follow the islands, and generating again keeps a painted spot |
| **4. Living islands** | Lifecycle, simulated and scrolling layers, formulas, overlay in the world | A storm crosses the map, and an island has changed when you return |
| **5. Terrain edits** | All five types, connected to ocean and distant levels | A crater across the planet edge has no cracks and is still there after a full lap |
| **6. Objects and resources** | Placement rules, collecting, depletion textures, sleeping, ground check | Collecting makes the area lighter. After sleeping, fewer crystals are there, at new positions. After a restart, the amounts are the same |
| **7. Player creations** | Streaming, detail levels, collision and saving of mesh chunks. Test meshes replace the creation tool | Test meshes load in time at 500 m/s, also across the planet edge, and are at the same place after a restart |

**Step 2 has the highest risk**, because loading at 500 m/s is the hardest part. The preparation times measured in step 1 are in [Planet.md](../SourceOfTruth/Planet.md#performance).

Step 5 does not need steps 3 and 4, so it can come earlier. Connect one real gameplay feature after step 4, for example wind that pushes the player. More layers are only useful once something reads them.

## Tests

Automated:

- An island generated alone is identical to the same island in the full planet.
- A new seed for one island changes no other island.
- Every ID, layer value and edit is the same after a full lap in X and Y.
- Layers have no jump at a sector border or the planet edge.
- After an edit across a chunk, sector and planet edge, neighboring meshes still match.
- At 500 m/s, collision is ready before the player arrives, also when turning and accelerating.
- Movement at 500 m/s never passes through a thin wall.
- Mesh, collision and density function agree before, during and after an edit.
- Every simulation stays within its limits after 10,000 updates.
- Consuming more than an area has returns only what was left.
- Sleeping many times without collecting never changes the depletion textures.
- After sleeping, every resource is in the area it belongs to, and white areas are empty.
- A depletion texture is the same after saving and loading.
- A creation saved and loaded has the same geometry and place, also when its ground is gone.

## Performance targets

| What | Target |
|---|---|
| One layer value | Below 1 µs |
| All simulated layers | 0.3 ms per frame |
| Edit with a 20 m radius, until visible | 0.1 s |
| Applying terrain results | 2 ms per frame, also at 500 m/s |
| Preparing collision for one chunk, from request to ready | Below 1 s, including waiting |
| Overlay | 2 ms per refresh, nothing when off |

These are goals. Measure after each step.

## Left out for now

- Speed limits near islands. They are a gameplay decision for later.
- The tool with which players create geometry.
- Swimming, buoyancy and damage from water. These are gameplay decisions.
- Water simulation, and dry caves below sea level.
- Different resource values above each other, such as on a hill and in the cave below it.
- Data maps that change after explosions. Only objects and the ocean react to edits.
- A preview of islands in the editor without pressing Play.

## When done

Move the facts to `SourceOfTruth/`, update [ProjectOverview.md](../SourceOfTruth/ProjectOverview.md), and delete this file.
