# Project Instructions

## Documentation

- Before starting a task, read [ProjectOverview.md](Documentation/SourceOfTruth/ProjectOverview.md) and the `Documentation/SourceOfTruth/` files related to it.
- Follow [DocumentationConvention.md](https://github.com/cholushkin/dev-conventions/blob/master/Documentation/DocumentationConvention.md) from the `dev-conventions` repo. In short:
  - `SourceOfTruth/` is fact. A task that changes behavior, setup or structure also updates it.
  - `Specifications/` are approved plans. Implement one only when asked. When it is done, move its content to `SourceOfTruth/` and delete it.
  - `Brainstorm/` holds ideas, not requirements. Read it only when asked.
  - `Decisions/` explains why. Update the existing file for a topic instead of adding a new one.
  - Keep each fact in one place and link to it from elsewhere.

## Original game reference

- [OriginalGame.md](Documentation/SourceOfTruth/OriginalGame.md) explains how the original Superflight works and where its decompiled C# sources are. Read it before working on flight, scoring, world generation, portals or the camera.
- Use those sources to understand the behavior, then write our own implementation. Do not copy code from them or add them to this repo.
- Do not guess missing tuning values. Say that they are unknown and expose them as editable properties.

## Working rules

- If asked to explain or discuss something, make no edits. Use simple English and go step by step.
- Be concise. Do not assume the developer knows every part of the project.
- Do not commit unless asked.
- Do not create new Unreal assets, Blueprints or maps without approval.
- Do not write comments that explain code unless asked.
- Write core mechanics in C++ so changes can be reviewed in Git. See [GameEngine.md](Documentation/Decisions/GameEngine.md).
- Expose values that need tuning as `UPROPERTY(EditAnywhere)` instead of hardcoding them.

## Unreal

- Build commands, required compiler and troubleshooting: [Setup-Win.md](Documentation/SourceOfTruth/Setup-Win.md).
- A command-line build fails while the editor is open. Ask the developer to close it; never close it yourself, because it may hold unsaved work.
- `.uasset` and `.umap` files are binary. Change them only through the editor, never as text.
- In World Partition maps, actors are saved as separate files in `Content/__ExternalActors__/`. Commit them together with the map.
- Never edit `Binaries/`, `DerivedDataCache/`, `Intermediate/` or `Saved/`. They are generated.
