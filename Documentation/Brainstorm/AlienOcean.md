# Alien Ocean

Four ways to build an ocean that is an intelligent being, not just water. The player should be able to read it from the air: is it calm, curious, angry? Has it noticed me?

**Chosen direction:** options 1 and 2. See the [draft plan](../Specifications/AlienOcean.md).

These are ideas, not requirements. Nothing here is built or measured. Numbers are starting points, and costs are estimates.

## Short version

| | 1. Mood Sea | 2. Thinking Skin | 3. Living Body | 4. Mirage |
|---|---|---|---|---|
| **Idea** | The whole sea changes its waves, color and light with its mood | Patterns and ripples spread over the surface, react to the player and leave memories | The sea grows shapes: arches, columns, tendrils, copies of things | The sea throws up one figure, freezes it for 5 seconds, then lets it fall |
| **Technology** | Wave formulas in a material | Small simulation on the GPU, stored in textures | 3D shapes from distance functions (SDF), blended into the water | One marching cubes mesh, moved by a shader |
| **Feels intelligent because** | It has emotions | It notices, thinks and remembers | It acts and builds | It shows you something |
| **Reacts to** | Global and regional values | Exact places and paths | Single events and targets | The player's path |
| **Alien look** | Medium | High | Very high | Very high |
| **Frame cost** | Low | Low to medium | Medium to high near a shape | Low to medium, only during a mirage |
| **Work and risk** | Small | Medium | Large | Medium |

**Recommendation:** aim for option 2 as the main look, and start with option 1, because option 2 needs its mesh and material anyway. Add option 4 or 3 later for rare, big moments. Option 4 is the cheaper one to try first.

## Starting point

- The [prototype ocean](../../Source/SuperFlight/Planet/PlanetLandscape.cpp) is one flat plane that follows the player. Its waves only change the lighting, so the surface has no real height. Options 1 to 3 need a denser mesh: fine near the camera, coarse far away.
- Its material is created in code and works only in the editor. A packaged game needs a real material asset, which needs approval.
- [Planet Landscape](PlanetLandscape.md#ocean) assumes a flat surface with no simulation. Option 2 or 3 would change that.

## Shared by all options: the ocean's mind

Keep the "mind" separate from the look. A C++ component holds a few values from 0 to 1, and the visuals only read them. The look can then change without touching gameplay.

| Value | Could rise when | Could look like |
|---|---|---|
| **Attention** | The player flies low, fast or stays in one place | Light and patterns gather under the player |
| **Agitation** | Explosions, crashes, damage to an island | Sharp, fast, chaotic waves |
| **Curiosity** | The player does something new | Slow swells that follow the player |
| **Sync** | The ocean "speaks" or prepares something | Waves line up into perfect, unnatural rhythms |
| **Health** | Story or player choices | Rich color and glow, or gray and still |

- **Change slowly.** Smooth every value over seconds, so the ocean feels huge.
- **Regional moods.** Each of the 168 hexagons could store its own values in a tiny 12 × 14 texture, blended across borders. One region is friendly, another remembers what you did.
- **Unnatural beats realistic.** Perfect calm in a circle around the player, or waves moving against each other, feels more intelligent than a bigger storm.

## Option 1: Mood Sea

**Picture:** a violet sea with slow, oily swells. You blow up a cliff. Over ten seconds the waves become sharp, the color darkens, and pulses of light run toward you.

**How it works**

1. A mesh around the camera is moved up and down by 8 to 16 summed **Gerstner waves** (a formula that gives sharp crests and wide valleys).
2. The mind sets their height, length, sharpness, speed and direction. Two or three presets, such as *calm*, *watching* and *angry*, are blended.
3. The surface uses Unreal's **Single Layer Water** shading, which handles color by depth and reflections.
4. Alien details go on top: glow inside the crests, thin-film rainbow colors, and slow veins of light under the surface.
5. C++ calculates the same waves, so gameplay knows the water height without asking the GPU.

**Good**

- Cheapest and easiest to tune.
- Works to the horizon.
- Easy to save: only a few numbers.

**Bad**

- It cannot remember a place or draw a wake.
- It can still look like normal water in strange colors.
- Changing wavelength or speed directly makes waves jump. Blend between two wave sets instead.

**First test:** three moods on three keys. Can someone name the mood from 200 m up without being told?

## Option 2: Thinking Skin

**Picture:** the sea is almost still. Coral-like lines crawl over it like thoughts. As you dive, they bend toward you and brighten. You pull up, and your path keeps glowing behind you.

**How it works**

1. Textures around the player store the state of the surface. A **compute shader** updates them every frame.
2. Two simple simulations run in them:
   - **Ripples** (wave equation): wakes, shock rings from explosions, signals travelling between islands.
   - **Patterns** (reaction-diffusion, the process often used to imitate animal skin): spots, stripes, mazes and cells that grow, split and heal.
3. A third channel stores **memory**: where the player flew or something exploded. It fades over minutes.
4. The material turns these values into height, color, glow and roughness, on top of calm waves from option 1.
5. The mind changes the pattern rules. Small changes switch between spots, stripes and chaos, so each mood has its own "handwriting".

**Starting size:** 1024 × 1024 cells of 2 m, covering about 2 × 2 km. Two copies at 8 bytes per cell use about 16 MB. A second, coarser layer with 16 m cells would cover about 16 × 16 km for the view from high up.

**Good**

- Reacts to the exact place and path of the player.
- Patterns are unpredictable but not random, which looks like thinking.
- Reads well from the air, where the player usually is.

**Bad**

- Only the area around the player is simulated. New areas need a ready-made pattern at the edge, or they appear empty.
- Exact water height is on the GPU. Gameplay should use only the simple waves, or accept a small delay.
- Lasting memory must be saved separately, in planet coordinates, so it is still there after flying around the world.
- The surface can move up and down, but cannot form arches or overhangs.

**First test:** a flat sea with patterns only, no waves. Fly low, then high. Does it seem to notice you?

## Option 3: Living Body

**Picture:** the sea bulges ahead of you. A column rises, splits and closes into an arch, a rough copy of the one you just flew through. It holds for a minute, then melts back.

This is close to the ocean in Stanisław Lem's *Solaris*, which builds huge temporary structures nobody understands.

**How it works**

1. Each formation is a **distance function (SDF)**: a formula giving the distance to a shape. Simple shapes are melted together with a "smooth minimum", which gives soft, liquid joints.
2. The same formula pulls the nearby sea upward, so the shape grows out of the water instead of cutting through it.
3. There are two ways to draw it:
   - **Raymarching** inside a box: a shader steps along each view ray until it hits the shape. Very fluid, but expensive when it fills the screen, and shadows and Lumen need extra work.
   - **A generated mesh:** the terrain already uses marching cubes, so its [mesher](../../Source/SuperFlight/Planet/PlanetMesher.cpp) may be reusable. Better lighting and collision, but updates are slower, so shapes should move slowly.
4. C++ can calculate the same formula for collision and distance. Flying close to a living arch could then give [proximity score](../SourceOfTruth/OriginalGame.md#distance-to-walls).
5. The mind chooses what to build: a gate for a friendly player, spikes for an enemy, a copy of a nearby rock out of curiosity.

**Good**

- The strongest alien moment, and it is gameplay: new things to fly through.
- Fits a world that already changes its terrain.

**Bad**

- The most work, and the highest frame cost.
- Good shapes and movement need a lot of design. Bad ones look like slime.
- Only for a few places at a time. The rest of the sea still needs option 1 or 2.
- A shape rising into a fast player can feel unfair. It needs a clear warning.

**First test:** one arch that rises over 10 seconds and sinks again. Is it fun to fly through while it moves?

## Option 4: Mirage

**Picture:** the sea ahead goes flat and silent. Water shoots up and becomes a giant figure, frozen in time, even the drops in the air. Five seconds later time returns, and it all falls down.

This is a cheaper relative of option 3: the shape is built once and never changes. Only the rise and fall move.

| Phase | Time | What you see |
|---|---|---|
| **Warning** | 2 s | The sea flattens and the eye ring of the [watching mood](../SourceOfTruth/Ocean.md#mood-spheres) appears |
| **Rise** | 1.5 s | The water bulges, then shoots up into the figure |
| **Freeze** | 5 s | Everything stops |
| **Fall** | 3 to 4 s | The figure collapses and sends out a ring |

**How it works**

1. The figure is a distance field, like the terrain, with its base blended into sea level.
2. Marching cubes builds the mesh once, in the background, during the warning. The [mesher](../../Source/SuperFlight/Planet/PlanetMesher.cpp) accepts only the planet's field now, so it needs a small change.
3. A shader moves the vertices for the rise and fall. In the fall, parts drop at different times and holes open in the surface.
4. It uses the ocean's colors, with small ripples sliding over the still shape. Spray hides the seam with the sea.

**What it could show**

- **A copy of a nearby arch.** Cheapest, because the shape data already exists.
- **The player:** a 100 m flying figure in their last pose.
- **A hand, face or creature.** Each needs a model converted into a distance field.
- **A hint:** the shape of something hidden on the next island.

**Good**

- A strong, surprising moment for much less work than option 3.
- No mesh rebuilding while it is visible.

**Bad**

- At 100 m/s the player travels 500 m during the freeze. The figure must rise far ahead, or the 5 seconds must start when the player is close.
- With 2 m voxels, a 100 m figure is only 50 voxels tall: good for bold silhouettes, not for faces.
- Water color depends on depth, so against the sky the figure may look like solid jelly.
- A solid figure would feel unfair. Let the player fly through it, and let touching it start the fall early.
- It must stay rare, perhaps one every few minutes, or it becomes scenery.

**First test:** a 100 m copy of an arch, started by a console command. Do the freeze and the fall feel magical?

## Suggested order

1. **Base:** denser mesh, the mind component and three moods (option 1).
2. **Signature:** ripples, patterns and memory near the player (option 2).
3. **Events:** one mirage (option 4), then one moving formation (option 3) if it works.

Stop after any step if the ocean already feels alive.

## Ready-made tools

Unreal 5.9 includes these, but the project does not enable them:

| Tool | Status in 5.9 | Use |
|---|---|---|
| **Water** plugin | Experimental | Has Gerstner waves, a detailed water mesh and buoyancy. Made for oceans placed in a level, so check that it works with our moving, wrapping world |
| **WaterAdvanced** plugin | Experimental | Has shallow water simulation and FFT ocean patches. A reference for option 2 |
| **Niagara Fluids** plugin | Beta | Fluid simulation, for splashes and small effects, not the whole sea |

**FFT ocean** is the usual choice for realistic water. It is not one of the options because its strength is looking like Earth. It could replace the base waves later.

## Risks for every option

| Risk | How to check early |
|---|---|
| Real waves rise through cave ceilings or cut into beaches | Lower the waves near rock, using the terrain's distance field. Test in a half-flooded cave |
| Distant waves flicker or repeat visibly | Look from 600 m up. Fade small waves with distance |
| Glow hides rocks and arches | Dive toward an arch at full brightness |
| The surface looks wrong from below | Test underwater early. It probably needs its own material |

## Open questions

- Can the player enter the ocean, or does touching it end the run? Options 3 and 4 depend on this most.
- Is the ocean friendly, hostile, or impossible to understand?
- Does it only react, or can it also change gameplay: wind, islands, portals?
- Should it remember the player between sessions?
- One mind for the whole planet, or a different character in each region?
