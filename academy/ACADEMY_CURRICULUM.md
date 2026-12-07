# AKIRA Academy — Learn by Making a Game

## Core promise
A learner who completes the beginner learning path should have built, tested and exported a small, complete 2D game—not merely watched demonstrations or clicked through editor tours.

The Academy is a permanent, offline-capable learning workspace. Skipping onboarding never removes access. Every lesson and concept can be revisited.

## Capstone game
The beginner path builds a small 2D platformer called **First Steps**:
- A player character that can move and jump.
- A small level with platforms and hazards.
- Collectibles.
- A goal/exit.
- Basic sound effects.
- A simple HUD showing collectibles.
- Win and restart behaviour.
- A standalone Windows build.

Keep the capstone deliberately small. It must be achievable by a first-time engine user using the built-in tools and provided starter assets. The user should still make meaningful choices and understand what they build.

## Learning path

### 0. Welcome and orientation
- What a project, scene, node/entity, component and asset mean in AKIRA.
- Editor tour with a skip button.
- Where to find the Academy later.
- Create or open the dedicated Academy practice project.

### 1. Your first project
- Create the First Steps project from a guided template.
- Learn the project browser and asset browser.
- Save, close and reopen the project.
- Exercise: change the project title and window resolution.

### 2. Make your first game art
- Open Sprite Studio.
- Create a simple player sprite using shapes or pixel tools.
- Create a ground/platform tile.
- Use the provided palette and starter assets if drawing is not desired.
- Import, rename and organize assets.
- Exercise: make one visual change and see it in the scene.

### 3. Build a level
- Create a scene.
- Place the player, platforms, collectibles, hazards and exit.
- Use snapping, layers and the hierarchy.
- Configure the camera and level bounds.
- Exercise: make a short playable route.

### 4. Make the player move
- Introduce C# scripts and the AKIRA gameplay API.
- Explain variables, functions and input actions in context.
- Add left/right movement and jumping.
- Run the game and tune movement values.
- Exercise: adjust speed and jump strength.

### 5. Add collisions and game rules
- Add player and world colliders.
- Explain collision layers and triggers.
- Collect an item when the player touches it.
- Restart when the player hits a hazard.
- Exercise: add another collectible and verify the counter.

### 6. Add animation and sound
- Create idle and run animation clips.
- Connect movement state to animation.
- Add jump/collect/win sound effects.
- Explain animation events only when needed.
- Exercise: change animation timing or sound volume.

### 7. Add the HUD and finish condition
- Create a simple collectible counter.
- Add a win message when the exit is reached.
- Add restart behaviour.
- Exercise: test both winning and restarting.

### 8. Test, debug and export
- Use play, pause and stop.
- Inspect objects and variables.
- Visualize collision shapes.
- Fix a deliberately introduced beginner-level bug.
- Export a standalone Windows build.
- Run the exported game outside the editor.

## Completion standard
The path is complete only when the learner has:
1. Built the capstone project through the lessons.
2. Played through the game successfully.
3. Tested the lose/restart and win paths.
4. Exported and launched the standalone build.
5. Passed a short knowledge check or completed practical checkpoints.

Do not mark a lesson complete merely because the user opened it.

## Academy as a permanent reference library
- Academy accessible from the main menu and project selector at all times.
- Dedicated Academy workspace/project with isolated practice projects.
- Lessons can be started, skipped, resumed, restarted and replayed.
- Users can bookmark a whole lesson or an individual concept.
- Concept bookmarks open at the exact concept anchor.
- Users can add notes to lessons, concepts and exercises.
- Search bookmarks, notes and lesson titles.
- Track not-started, in-progress, completed and skipped states.
- Store progress and notes locally; no account required.
- Provide “reset exercise” separately from “reset learning progress”.

## Stable content identifiers
Use stable IDs, not paragraph numbers or screen coordinates. Examples:
- `getting_started.create_project`
- `sprite_studio.layers`
- `physics.collision_layers`
- `scripting.input_actions`
- `export.windows_build`

When content is reorganized, preserve IDs or provide migration aliases so bookmarks and notes continue to work.

## Interactive tutorial behaviour
- Highlight the actual editor control being discussed.
- Explain the purpose before asking the learner to use it.
- Allow the learner to pause, skip or exit.
- Never trap the user in a forced tutorial.
- Provide a “Why am I doing this?” explanation.
- Provide a resettable practice state.
- Detect completion through actual project state where practical, not just button clicks.

## Content format
Keep lesson content data-driven and versioned. A lesson record should include:
- Stable lesson ID and concept IDs.
- Title, summary and learning objectives.
- Minimum/maximum compatible AKIRA version.
- Prerequisites.
- Steps and exercise instructions.
- Completion criteria.
- Related concepts.
- Asset/project references.
- Localization-ready text fields.

The Academy must work offline after installation.
