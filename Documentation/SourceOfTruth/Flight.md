# Flight

The player character (`SuperFlightCharacter`) has two flight controllers and can switch between them at runtime, also in the air. Both use Unreal's Character Movement component in Flying mode. This is not the original game's flight model; see [OriginalGame.md](OriginalGame.md) for that.

## Controls

| Action | Gamepad | Keyboard |
|---|---|---|
| Start or stop flight | Double-tap jump | Double-tap Space |
| Move | Left stick | WASD |
| Look | Right stick | Mouse |
| Up / down (controller 1 only) | Right / left trigger | Space / C |
| Select controller 1 or 2 | D-pad left / right | 1 / 2 |

Selecting a controller does not start flight. Moving down onto walkable ground ends it.

## Controllers

| | 1: Built-in | 2: Superhero |
|---|---|---|
| Forward | Horizontal, from camera yaw | Where the camera points, including pitch |
| Up and down | Separate input | Camera pitch |
| Body | Turns toward the movement direction | Follows the camera and leans strongly into the movement |

Controller 2 reimplements in C++ the design described in [UE5 Superhero Flight System](https://github.com/kn-404/UE5_Superhero-Flight-System). Its maximum speed (1500) and braking (3000) come from there. Its flying animations are not included. All other values are starting points to tune.

Only the mesh pitches and leans. The collision capsule stays upright.

## Flight beam

While the character flies, a translucent beam goes straight down to the ground, or to the sea if that is higher. A flat ring surrounds it every 2 m and spins. The effect is faint next to the character and fully visible 12 m below. It disappears as soon as flight ends.

| File | Job |
|---|---|
| `Flight/FlightBeamComponent` | Finds the ground with one line trace per frame and sets the beam length and number of rings |
| `Shaders/FlightBeam.ush` | Ring shape and pattern, spin, beam flow and fade |
| `Content/Flight/M_FlightBeam` | Unlit translucent material for both the beam and the rings |

- The beam is one cylinder. Each ring is a flat square of two triangles; the shader cuts the ring shape and turns the pattern. All rings are instances, so the effect is two meshes to draw.
- Rings keep their distance from the character, not from the ground.
- Size, spacing, spin, color, opacity and fade are in the **Flight Beam** category of the `FlightBeam` component in `BP_ThirdPersonCharacter`. Changes apply when flight starts. The component overrides the parameters of the material.
- The beam is at most 1,000 m long (`MaxLength`).
- After changing the shader file, run `recompileshaders material M_FlightBeam`.

## Tuning

All values are in the **Flight** category of `BP_ThirdPersonCharacter`. `BuiltInFlight` and `SuperheroFlight` hold the settings of each controller. `FlightAnimation` is the looping pose used in flight, currently the template's falling animation.

The flight input actions are created in C++ (`CreateFlightInput`), not as assets in `Content/Input/`.

Flight is written for single player. It is not replicated.
