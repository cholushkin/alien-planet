# Alien Vision Planet

What would it feel like to fly over a lavender sea under a violet sky, with a pale gold planet hanging low over the horizon? Try warm sunlight on the tops of the rocks and cool shadows underneath. The test is whether you can still see the opening in an arch when you dive toward it.

These are experiments, not requirements. The colors and numbers are starting points, not a tested preset.

## Where to try it

- **Quick sky test:** In `Lvl_ThirdPerson`, open **Window > Env. Light Mixer** and choose **Normal+Advanced**. Start in the editor viewport. The map already has a sky dome (`SM_SkySphere` with `M_SimpleSkyDome`), sun, atmosphere, clouds and fog.
- **Why Play looks different:** With the current [preview settings](../../Config/DefaultPlanet.ini), Play opens a separate map and [creates its own lighting](../../Source/SuperFlight/Planet/PlanetLandscape.cpp). A sphere placed in `Lvl_ThirdPerson` won't come along. To test that level directly, temporarily set `bStartOnPlay=False` in `DefaultPlanet.ini`, then restore it after the test.
- **Test above the islands:** Try a separate Basic level, e.g. `Lvl_AlienVision`, with a `PlanetLandscape` actor and a `DirectionalLight`. Keep the light so the landscape uses the level's lighting instead of creating another setup. See [Planet Landscape](PlanetLandscape.md) and [flight controls](../SourceOfTruth/Flight.md).

## Easy: change the existing lighting

Change one thing at a time. Compare the same view at sea level and above the island.

| What to change | Where | What to try |
|---|---|---|
| Sun angle and color | `DirectionalLight` | Hold **Ctrl+L** and move the mouse to lower the sun. Try a pale gold **Light Color**. Look for long shadows that show the shape of the rocks. |
| Sky color | `SkyAtmosphere` > **Rayleigh Scattering** | Try linear RGB **0.021, 0.006, 0.033**. Leave **Rayleigh Scattering Scale** alone at first. |
| Glow around the sun | `SkyAtmosphere` > **Mie Scattering Scale** | Increase it for more haze and a brighter halo. Reduce it if the sky washes out. |
| Light in shadows | `SkyLight` | Check **Real Time Capture**. Lower **Intensity Scale** a little if the shadows look flat. Can you still see the walls inside a cave? |
| Low mist | `ExponentialHeightFog` | Try a muted lavender **Fog Inscattering Color**. Adjust **Fog Density** and **Fog Height Falloff** so the mist thins as you climb. |
| Final color | `PostProcessVolume` > **Color Grading** | Tint shadows slightly cool and highlights warm. Do this last. Check the ocean and the character as well as the sky. |

## Intermediate: add a real planet

Keep the sky dome for the background. Use a separate **lit sphere** for the planet so the sun lights one side and leaves the other in shadow.

1. Drag **Sphere** from **Place Actors** into the level. The basic sphere is 1 m across at scale 1.
2. For a first view from `PlayerStart` in `Lvl_ThirdPerson`, try **Location** `(1000000, 0, 500000)` cm and **Scale** `(2000, 2000, 2000)`. Look along +X, about 27° up. The planet should span about 10° of sky. In the island test, use the same offset from the flight start instead.
3. Set **Collision Presets > NoCollision** and turn off **Cast Shadow**. It will still receive sunlight. In a World Partition level, uncheck **Is Spatially Loaded** so distance alone won't unload it.
4. Create `M_Planet`: **Opaque**, **Default Lit**, a pale gold color or texture in **Base Color**, **Roughness** around `0.85`, no emissive light. Apply it to the sphere.
5. Move the sun with **Ctrl+L**. Try a 90° angle between the sun and planet for a half-lit disk. Bring the sun closer to the planet's direction for a crescent.

If the planet disappears, hide `VolumetricCloud` briefly to check for cloud cover. If fog hides it, test **Fog Cutoff Distance** at `600000` cm in the small level. This also removes height fog from distant terrain, so don't assume it will work over the islands. It doesn't remove volumetric fog or atmospheric haze.

Other experiments:

- **A smaller moon:** Duplicate the sphere, change its size and direction, and give it a darker rocky surface. Check that both lit sides point toward the same sun.
- **A second sun:** Add a weaker `DirectionalLight` with **Atmosphere Sun Light** enabled and **Atmosphere Sun Light Index** set to `1`. Move it with **Ctrl+Shift+L**. Do the two sets of shadows help or hurt depth perception?

## Harder: custom assets and flight behavior

- **Clouds:** Make a volumetric cloud material with long, thin bands. Leave gaps where the planet can show through.
- **Planet surface:** Try gas bands, a thin atmospheric rim and a separate ring mesh. Check the silhouette against both the bright horizon and the dark upper sky.
- **Stars and nebulae:** Create a project sky material that keeps the existing sun and atmosphere. Add a faint star field or nebula texture. Avoid editing the engine material.
- **Long flights:** A fixed sphere shifts across the sky as you fly past it. For a distant planet, try a Blueprint or C++ actor that follows the camera's **position only**. Keep the offset in world space, not camera space. Turning should let the planet leave the frame. If the sky dome is visible, keep it centered on the camera too.
- **Different worlds:** Could each seed pick a palette for the sky, fog, sun and planet? Try one palette per world before changing it between islands. A shared sky could help players keep their bearings.

## What to check in flight

- Fly sideways across the ocean. Does the planet stay in the same direction while nearby rocks move past it?
- Climb above the clouds, then dive under an arch. Can you still judge the distance to the walls?
- Compare the sky with the ocean reflection. Does the water look like it belongs under this sky?

## Unreal references

- [Environment Light Mixer](https://dev.epicgames.com/documentation/unreal-engine/environment-light-mixer-in-unreal-engine?application_version=5.9)
- [Sky Atmosphere and sun shortcuts](https://dev.epicgames.com/documentation/en-us/unreal-engine/sky-atmosphere-component-in-unreal-engine)
- [Sky Atmosphere properties](https://dev.epicgames.com/documentation/unreal-engine/sky-atmosphere-component-properties-in-unreal-engine)
- [Exponential Height Fog](https://dev.epicgames.com/documentation/en-us/unreal-engine/exponential-height-fog-in-unreal-engine)
- [Material shading models](https://dev.epicgames.com/documentation/en-us/unreal-engine/shading-models-in-unreal-engine)
