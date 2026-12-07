# AKIRA — Master Product and Engineering Specification

## 1. Product definition
AKIRA is a native, Windows-first, 2D game engine and integrated development environment. It aims to make the full game-making workflow approachable: asset creation, scene construction, animation, gameplay scripting, testing, debugging and export.

It is not a 3D engine, browser editor, AI game generator or cloud-dependent platform. V1 contains no AI features.

## 2. Product principles
- Beginner-friendly, without limiting advanced users.
- Native desktop performance.
- Offline-first and local-project oriented.
- Integrated creative tools.
- Modular and testable architecture.
- Clear errors and useful debugging.
- Portable project format.
- Honest, benchmark-backed performance claims.
- No mandatory account, subscription or paid service.

## 3. Initial technology proposal
- Engine: C++20.
- Editor: C++ and Qt 6/QML.
- Gameplay scripting: C#/.NET.
- Renderer: OpenGL behind an abstraction.
- Physics: Box2D.
- Audio: miniaudio.
- Platform/input: SDL3.
- Build: CMake.
- Tests: GoogleTest or equivalent.

Validate dependency versions, licenses, Qt/SDL event-loop and graphics-context integration, .NET hosting, packaging and cross-platform feasibility before locking the design.

## 4. Major subsystems
- Core: lifecycle, logging, events, time, configuration, errors.
- Platform: windows, input, files, display.
- Renderer: sprites, textures, cameras, layers, batching, render targets.
- Scene: scenes, entities, components, serialization, reusable objects.
- Physics: bodies, colliders, triggers, layers, raycasts.
- Animation: clips, timelines, keyframes, state machines, events.
- Audio: music, effects, mixing and playback.
- Resources: importing, caching, references and dependency tracking.
- Scripting: C# host, engine API, script lifecycle, diagnostics.
- Editor: viewport, hierarchy, inspector, asset browser, workspaces.
- Academy: lessons, practice projects, bookmarks, notes and progress.

## 5. Editor
Provide a native editor with project selection, scene viewport, hierarchy, inspector, asset browser, toolbar, console and debug controls. Support configurable workspaces for Scene, Sprite, Animation, Tilemap, Script and Debug tasks. Use progressive disclosure so beginners are not overwhelmed.

Scene editing should support selection, transform tools, snapping, layers, multi-selection, undo/redo, save/load and camera controls.

## 6. Integrated creative tools
### Sprite Studio
Pixel drawing, pencil, eraser, fill, shape and line tools, selection, layers, palettes, symmetry, grid, zoom, onion skin, animation preview and export.

### Modular Character Creator
Construct editable characters from modular parts such as heads, eyes, hair, bodies, clothes and accessories. No AI generation.

### Shape Asset Creator
Build sprites from editable circles, rectangles, paths, lines and polygons.

### Procedural Asset Studio
Rule-based, deterministic and editable generation for simple environmental assets such as trees, rocks, grass, clouds and dungeon elements. No AI.

### Tile Studio
Tilesets, terrain painting, auto-tiling, variants, flips, rotation, collision setup, layers and large-tileset performance.

### Animation Studio
Timeline, keyframes, sprite clips, playback, onion skin, interpolation, events, attachment points and state machines.

A distinctive future workflow is a unified animation/gameplay timeline for hitboxes, hurtboxes, damage, invincibility windows, sounds, effects and attachment points.

### UI Studio
Visual creation of HUDs, health bars, buttons, dialogue boxes, menus, inventory layouts and nine-slice panels.

Other future creative tools may include particles, dialogue, parallax, camera boundaries and transitions.

## 7. Gameplay
Use a documented entity-component or equivalent compositional model. Provide Transform, Sprite Renderer, Camera, Rigidbody, Collider, Audio Source, Animation Player and Script components.

C# should be the primary gameplay language. Expose a stable API for input, scene access, components, physics, animation and audio. Support script compilation, attachment, lifecycle, diagnostics and safe reload where feasible.

Do not promise a secure sandbox merely because scripts use .NET; define the actual execution and trust model.

## 8. Debugging
Provide play/pause/stop, object and component inspection, variable inspection, collision visualization, physics visualization, animation-state inspection, script errors and performance statistics. Allow safe live property tweaking with clear restart requirements for unsupported changes.

## 9. Asset and project management
Provide an asset browser with search, preview, import settings, metadata, duplicate/unused detection, dependency tracking and texture-atlas support. Use stable asset IDs/references so moving files does not silently break scenes.

Projects should be portable and local. A possible initial layout:
- Assets/
- Scenes/
- Scripts/
- Prefabs/
- Audio/
- Animations/
- Tilemaps/
- UI/
- Settings/
- Cache/

The exact layout may evolve; document it and maintain migrations.

## 10. Export
First target: standalone Windows games. Later evaluate Linux, macOS, Android and web. Exported games must run without the editor. Do not advertise a target platform until an end-to-end build and runtime test passes.

## 11. Academy
AKIRA Academy is a permanent, offline-capable learning workspace and dedicated practice project. It remains accessible whether onboarding was skipped or completed.

Its beginner curriculum must take a learner from zero to a small complete 2D game. See `academy/ACADEMY_CURRICULUM.md` for the proposed capstone and lessons.

Users can start, skip, resume, replay and reset lessons. They can bookmark whole lessons or individual concepts, add notes, search their personal library and track not-started/in-progress/completed/skipped states. Bookmarks must use stable concept IDs and survive content reorganization. Learning content is data-driven and versioned. Interactive steps should operate on the actual editor where practical and must never trap the learner.

## 12. Performance
Lightweightness is a first-class engineering goal. Keep editor-only systems out of exported builds, load resources on demand, avoid unnecessary idle work, keep dependencies lean and package only required runtime modules/assets where reliable.

See `architecture/PERFORMANCE_AND_LIGHTWEIGHTNESS.md`. Measure against a documented Godot baseline using equivalent projects and hardware. Separate editor footprint from exported runtime footprint. Do not make unsupported “lighter than Godot” claims.

## 13. Reliability, security and quality
Validate imported files, handle corrupted assets, use recoverable saving/autosave, report actionable errors and avoid automatically executing untrusted scripts. Maintain unit, integration, rendering, physics, scripting, import, serialization, export and performance tests.

AI coding agents must inspect existing code before modifying it, make modular changes, compile and test after meaningful work, report failures honestly, preserve existing functionality and never claim untested features work.

## 14. Four-month functional-alpha plan
### Month 1 — Foundation
Repository, build system, core lifecycle, logging, window, input, basic rendering, editor shell and tests. Deliver a native app that renders a textured sprite.

### Month 2 — Engine/editor workflow
Scene model, entities/components, sprite rendering, hierarchy, inspector, asset browser, camera, basic physics and scene serialization. Prototype C# integration early.

### Month 3 — Playable game workflow
Sprite Studio MVP, animation basics, tilemap MVP, colliders, C# scripts, audio, runtime preview and basic debugger.

### Month 4 — Academy and stabilization
Beginner capstone lessons, concept bookmarks, notes, progress, sample projects, Windows export, testing, bug fixing and documentation.

Four months means a functional alpha, not a production-grade engine. Prefer complete vertical slices over many unfinished subsystems.

## 15. First implementation task
Before building the full engine, produce:
1. Feasibility and risk assessment.
2. Dependency/license report.
3. Repository and module structure.
4. Architecture and dependency diagrams.
5. Build instructions.
6. Milestones and acceptance tests.

Then implement a minimal vertical slice:
- Launch native application.
- Create window.
- Initialize renderer.
- Draw a background and textured sprite.
- Handle basic input.
- Shut down cleanly.

Compile, run and verify it before expanding scope.

## 16. Definition of a successful alpha
A new user can create a project, create or import a sprite, build a scene, add a camera and collider, attach a C# script, run and debug a small game, save/reopen it, export a standalone Windows build, and use the Academy to learn and bookmark concepts offline.

## Final principle
Build an engine that helps people make games—not an engine that makes people spend all their time learning the engine.
