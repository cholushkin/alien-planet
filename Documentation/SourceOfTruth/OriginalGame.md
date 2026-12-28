# Original Game Reference

How the original Superflight (v1.05, Unity 2017.2.0) works, based on its decompiled C# code. This describes the **original**, not our game. What our project contains now: [ProjectOverview.md](ProjectOverview.md).

## Where the sources are

[`D:\Reaped\SuperFlight\`](file:///D:/Reaped/SuperFlight/), on the development PC only. They are not part of this repo and must not be added to it: the code belongs to the game's developers and the plugin authors. Use it to understand how things work, then write our own version.

| Folder | Contents |
|---|---|
| `Assembly-CSharp/` | The game's code, plus the Amplify Motion and Unity Standard Assets image effects |
| `Assembly-CSharp-firstpass/` | Steamworks.NET (Steam API wrapper) |
| `AmplifyMotion/` | Almost empty stub |

The sources were made with the ILSpy 10.0.1 decompiler as C# 7.3 projects, and they compile. Names of classes, methods and fields are original; comments and local variable names are lost.

**What is missing:** values set in the Unity Inspector (speeds, forces, curves, preset weights), prefabs, models, textures, shaders and scenes. They are in the game's data files. The formulas below are exact, but most numbers are unknown.

## Where to look

Paths are relative to `Assembly-CSharp/`.

| Topic | Files |
|---|---|
| Flight | `PlayerMovement.cs` (used by the rest of the code), `TempPlayerMovement.cs` (another version) |
| Distance to walls | `PlayerProximeter.cs` |
| Score, combo, multiplier | `ScoreManager.cs`, `PraiseSettings.cs`, `UIManager.cs` |
| World generation | `LevelGenerator.cs`, `TerrainPreset.cs` |
| Seeds and saved worlds | `World.cs`, `WorldManager.cs`, `StringToSeed.cs`, `SaveGame.cs` |
| Colors and fog | `ColorGenerator.cs`, `ColorPreset.cs` |
| Run flow: death, portals, reset | `LocalGameManager.cs`, `Portal.cs`, `LevelBottomTrigger.cs`, `LevelBottomFX.cs` |
| Camera | `CameraManager.cs` |

## Flight

`PlayerMovement.Move()` runs every physics step (`FixedUpdate`) and pushes a rigidbody with forces and torques.

**Speed.** `currentSpeed` is the strength of the forward push, not the real velocity. Each step:

```text
slope = -forward.y                        // 1 = straight down, -1 = straight up
currentSpeed += slope * (slope > 0 ? acceleration.down : acceleration.up)
currentSpeed -= dragConstant
currentSpeed = clamp(currentSpeed, min, max)
```

So diving gains speed, climbing loses it, and level flight slowly loses it.

**Stall.** `stall = stallCurve(1 - speed01)`, where `speed01` is the speed between min and max, from 0 to 1. As the player slows down:

- a downward force grows (`maxStallForce * stall`);
- the nose is turned down automatically;
- pulling up gets weaker (`1 - stall`).

**Forces per step:** forward push `currentSpeed`, plus the stall force, plus a sideways force while turning.

**Steering.**

- Pitch input adds torque, up to separate limits for up and down. Positive vertical input means nose down.
- Horizontal input adds yaw torque and the sideways force. Both fade with a curve that depends on how steep the flight is.
- The body banks into the turn: roll is smoothly moved toward `-maxRotation * input`.
- When the flight gets steeper upward than `RotationLimits.x`, the rotation is pushed back to that limit.

Touching anything that is not the player while flying means death.

## Distance to walls

`PlayerProximeter` casts 16 thin boxes in a circle around the player, every frame.

- `proximityAmount` (0 to 1): the average closeness over all 16 directions. It is high only when walls are close on many sides.
- `distanceToNearestObstecle` (0 to 1): closeness of the nearest hit. Despite the name, 1 means touching.

## Score

- **Per frame:** `proximityCurve(proximity) * speedCurve(speed01) * surroundCurve(walls) * maxScorePerFrame * multiplier + bonus`, scaled by `60 * deltaTime`.
- **Combo:** starts when `proximityAmount` is above 0. It ends after `secondsToComboComplete` away from walls, and its points are added to the run score.
- **Multiplier:** grows with combo time along a curve, up to `secondsToFullMultiplyer`.
- **Crash:** the current combo is lost. The run score already banked is kept and compared with the high score.

Praises give a bonus when all their conditions are met. These are the defaults in code; the Inspector may override them:

| Praise | Closeness | Speed (0 to 1) |
|---|---|---|
| Holy Shit | `proximityAmount` > 0.85 | > 0.6 |
| Awesome | nearest wall > 0.99 | > 0.6 |
| Godlike | `proximityAmount` > 0.9 and walls on > 0.8 of sides | > 0.6 |

## World generation

A world is one integer seed. `GenerateLevel` sets the random generator to that seed, then:

1. picks a color preset by weight and generates colors, fog, light and sky;
2. picks a terrain preset by weight;
3. runs the preset's list of **probes** in order, each a random number of times;
4. removes objects in front of and below the player's start position.

Probe types:

| Type | What it does |
|---|---|
| Object | Places a main rock shape with random position, rotation and scale |
| Cosmetic | Places a small prop |
| Ereaser | Casts a ray and deletes what it hits |
| Portal | Places a portal |
| Custom | Places a given object |
| NoSpawn, Transformer | Do nothing (empty in code) |

An object is either floating or attached. For an attached one, a ray goes from a random point toward an existing object, and the new one is placed where the ray hits. This is what makes shapes grow into connected formations.

Text seeds are turned into numbers by `StringToSeed`. The first few worlds of a new save come from a fixed list of seeds.

## Run flow

States: `Menu`, `Flying`, `Paused`, `Dead`, `Completed`.

| Event | What happens |
|---|---|
| Crash | The run ends, the score is saved |
| Portal | New world. The combo is banked, a bonus is added, and the run continues |
| Falling below the world, or flying too far to the side | New world, and the run continues, without banking the combo or a bonus |

After a world change the player starts at the spawn point, keeping their pitch and roll but with yaw reset.

## Camera

`CameraManager` follows behind the smoothed velocity direction, not the body rotation. Field of view and distance change with speed, and the camera shakes with speed multiplied by proximity.

## Watch out when reimplementing

- **Tied to the physics rate.** `acceleration` and `dragConstant` are added per physics step without delta time. In Unreal, multiply by delta time and tune again.
- **Tied to the frame rate.** Points are cut to whole numbers every frame, so the score depends on FPS.
- **Wall counter bug.** `numberOfObsteclesInTheSurronding` is never reset, so the "walls on many sides" value only grows during a run. The tunnel bonus and the Godlike condition do not work as their names suggest.
- **Units and axes.** Unity uses meters with Y up and Z forward. Unreal uses centimeters with Z up and X forward.
- **Seeds are not portable.** Unity's and Unreal's random generators differ, so the same seed gives a different world.
