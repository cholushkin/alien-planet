## A. Planet and flight

- **Planet generation.** Generate the same planet for every player.
  - **World definition.** Store the world ID, seed and generator version.
  - **World coordinates.** Map each position to one location, even after a full lap.
- **Island generation.** Recreate each island from its ID and seed.
  - **Island types.** Generate distinct landforms, including floating islands.
  - **Terrain density.** Define solid rock, caves and the seabed.
- **Terrain streaming and collision.** Keep terrain ready along the flight path.
  - **Chunk streaming.** Build nearby chunks and unload distant ones.
  - **Collision.** Keep collision, terrain queries and visible surfaces aligned at high speed and across world boundaries.
- **Character and flight controllers.** Control movement on land, in the air and underwater.
  - **Input and camera.** Refine steering, camera tracking and transitions between movement modes.
  - **Flight tuning.** Expose acceleration, braking and flight range as settings.
- **Environment and effects.** Connect the planet's appearance and sound to gameplay.
  - **Atmosphere.** Set up the sky, lighting, fog and underwater rendering.
  - **Ocean reactions.** Trigger waves and surface effects from player actions.
  - **Flight feedback.** Drive trails, particles and sound from movement events.

## B. Expeditions and local gameplay

- **Towers, navigation and expeditions.** Let players explore from known towers.
  - **Tower generation.** Place towers and define spawn points.
  - **Navigation.** Show landmarks and discoveries on the player map.
  - **Expedition lifecycle.** Start a run at a tower and clear temporary changes when it ends.
- **Save/load.** Restore player progress between expeditions.
  - **Local storage.** Save versioned player records, expedition results and world references.
  - **World reconstruction.** Regenerate terrain from the world definition instead of saving meshes.
- **Drilling and resource generation.** Let players mine without altering shared terrain.
  - **Resource maps.** Use layered density maps to place resources in rock.
  - **Temporary tunnels.** Rebuild affected meshes and collision for the current player only.
- **Mining, inventory and crafting.** Turn extracted resources into equipment.
  - **Mining yield.** Calculate the amount extracted and update inventory.
  - **Depletion and recovery.** Track resource availability per player and tower.
  - **Crafting.** Start with one resource and one pendulum recipe.
- **Procedural construction.** Build temporary structures during an expedition.
  - **Structure generation.** Reproduce a structure from its type, seed and placement.
  - **Placement checks.** Check terrain clearance, protect routes and prevent underwater construction.

## C. Asynchronous multiplayer

- **Accounts and world service.** Store player progress and shared changes on the server.
  - **Player identity.** Associate each account with its progress and ownership records.
  - **Regional sync.** Load nearby structures and refresh changed regions after reconnecting.
- **Permanence Pendulums.** Preserve player-built structures inside a sphere.
  - **Placement and radius.** Check ownership and prevent overlapping spheres on the server.
  - **Persistence.** Keep protected structures between runs without saving drilled terrain.
  - **Movement and removal.** Update protection when a pendulum moves, changes radius or is dismantled.
- **Proposals and review.** Let players propose changes for the local architect to approve.
  - **Submission.** Record the author, target pendulum, base revision and structure details.
  - **Preview.** Show a transparent, non-interactive structure until approval.
  - **Review.** Let the architect compare the proposal with existing structures and accept or reject it.
  - **Publication.** Recheck ownership, revision and placement. Apply the change once and sync the affected region.
- **Community and ownership.** Let players support useful sites and claim public pendulums.
  - **Likes.** Keep proposal feedback separate from support for a pendulum.
  - **Ownership stability.** Reduce stability over time and restore it through visits and support.
  - **Public status.** Release ownership at zero stability without removing structures.
  - **Claims.** Resolve competing claims on the server and charge only the successful claimant.
- **Scale and reliability.** Test the shared world under load and after interruptions.
  - **Load testing.** Measure busy regions and long review queues before setting capacity targets.
  - **Retry handling.** Prevent duplicate structures when an approval is retried.
  - **Recovery testing.** Verify that an approved structure survives a server restart and a full lap while private tunnels disappear after the run.
