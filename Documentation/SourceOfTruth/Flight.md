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

## Tuning

All values are in the **Flight** category of `BP_ThirdPersonCharacter`. `BuiltInFlight` and `SuperheroFlight` hold the settings of each controller. `FlightAnimation` is the looping pose used in flight, currently the template's falling animation.

The flight input actions are created in C++ (`CreateFlightInput`), not as assets in `Content/Input/`.

Flight is written for single player. It is not replicated.
