# Game Engine

**Decision:** Unreal Engine 5.9, with core mechanics in C++.

## Problem

The game needs a large outdoor world and an animated character. Most of the work will be done by AI agents (Claude Code, Codex), with as little manual scene assembly as possible.

## Why Unreal

- It already includes more of what the game needs: World Partition streaming, Landscape, and a Third Person template with an animated character and camera.
- Agents can edit C++ directly and reach the editor through Unreal MCP.

## Why C++ for core mechanics

Changes to C++ can be reviewed in Git. Blueprints are binary files, so their changes cannot be read in a diff.

## Why not Unity

Unity was the main alternative. It has text-based scenes, C# tooling, and existing experience from other projects. World streaming would have to be built or adopted separately.

## Trade-offs

- Unreal MCP is experimental, so its tools may change.
- A C++ project needs a specific compiler version. See [Setup-Win.md](../SourceOfTruth/Setup-Win.md).

Reconsider Unity if agents often need manual help in the Unreal editor.
