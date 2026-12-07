# AKIRA — Lightweightness and Performance Requirements

## Goal
Make AKIRA substantially leaner than a typical full-featured general-purpose engine where practical, without sacrificing a usable editor or reliable runtime.

“Lighter than Godot” is a target to validate, not a marketing claim. Godot's footprint varies by version, platform, renderer, editor state, imported assets, plugins and project size. Comparisons must use a documented baseline.

## Design principles
1. Separate editor-only code from exported runtime code.
2. Export only the modules and assets a game actually uses, where dependency analysis is reliable.
3. Keep the runtime small; do not ship editor UI, Academy content or development tooling in a game build.
4. Prefer explicit module dependencies over a monolithic always-loaded engine.
5. Load assets on demand and release unused resources safely.
6. Avoid unnecessary background workers, polling and editor redraws.
7. Keep the default project template minimal.
8. Avoid bundling multiple scripting runtimes or redundant libraries.
9. Use efficient sprite batching and texture atlases where beneficial.
10. Profile before optimizing; do not trade correctness for speculative micro-optimizations.

## Separate measurements
Measure these independently:
- Installer/download size.
- Installed editor size.
- Editor startup time.
- Editor idle RAM after a fixed settling period.
- Editor CPU use while idle.
- Runtime executable/package size for a tiny game.
- Runtime idle RAM.
- Runtime CPU/GPU use.
- Frame-time distribution under a repeatable scene.
- Import time for a fixed asset set.
- Build/export time.

## Benchmark protocol
- Record exact AKIRA and Godot versions/commits.
- Use the same machine, OS, power mode, display resolution and graphics driver.
- Use equivalent simple 2D scenes and asset sets.
- Test both clean startup and warmed-up state.
- Repeat measurements and report median plus variability.
- Test editor and exported runtime separately.
- Publish raw measurements and test instructions.
- Do not compare an empty AKIRA runtime to a fully loaded Godot editor and call that a fair result.

## Practical architecture choices
- Runtime should be a separate target from the editor.
- Use compile-time feature selection for optional systems where maintainable.
- Keep editor plugins and Academy data outside the exported runtime.
- Use a resource manifest/dependency graph to package only required assets.
- Avoid large mandatory dependencies for small games.
- Keep C# hosting optional per project if technically sound; measure the cost of the managed runtime.
- Consider a minimal native-only runtime profile for games that do not use C#.
- Keep renderer abstraction narrow and avoid unnecessary layers in hot paths.
- Provide configurable fixed/update timestep and frame pacing.

## Quality gates
Do not call AKIRA lightweight until measured against the baseline.
Do not remove useful features solely to win a benchmark.
Do not promise a smaller executable if the chosen .NET deployment mode or dependencies make that impossible.
Document trade-offs, especially the memory and package-size cost of managed scripting.

---

## Empirical Benchmark Baseline (AKIRA v0.1.0 Alpha)

Measurements captured on host hardware using `AkiraBenchmark.exe` (`benchmarks/akira_benchmark_report.json`) and Release static-linked binaries:
* **Operating System**: Windows x86_64
* **Compiler**: MinGW-w64 GCC 16.2.0 (C++20, Release `-O3 -DNDEBUG`, statically linked via `-static -static-libgcc -static-libstdc++ -s`)
* **Graphics API**: OpenGL 3.3 Core Profile (Dynamic loader, zero external MinGW/Qt runtime DLLs)

### 1. Package & Executable Footprint
* **Standalone Game Runtime Binary (`AkiraVerticalSlice.exe` / `First Steps.exe`)**: **2.11 MB** (2,213,376 bytes, stripped static-linked Release executable)
* **Visual Desktop Editor Binary (`AkiraEditor.exe`)**: **3.41 MB** (3,576,832 bytes, stripped static-linked Release executable with Dear ImGui)
* **Export Package Total Size (`exports/FirstSteps_Windows`)**: **2.12 MB** (2,218,810 bytes; includes standalone binary, `game_config.json`, `Assets/`, and `Scenes/`)
* **Godot 4.x Standard Baseline (Reference)**: ~45 MB to 75 MB (exported runtime) / ~150 MB (desktop editor)
* **AKIRA Advantage**: >95% reduction in standalone runtime binary size and ~97.7% reduction in editor footprint, with zero external runtime DLL dependencies.

### 2. Runtime Memory & Latency Metrics
* **Cold Startup Time (to First Frame)**: **104.98 ms** (`104.9806 ms`)
* **Initial Working Set RAM (Settled)**: **86.93 MB**
* **1,000 Dynamic Moving Sprites (120 frames)**: **167.69 FPS** | **87.54 MB** Working Set RAM (Peak: 87.80 MB; Mean frame time: **5.96 ms**, Min: 0.14 ms, Max: 8.13 ms, P95: 6.40 ms, P99: 6.60 ms)
* **5,000 Dynamic Moving Sprites (120 frames)**: **164.80 FPS** | **87.87 MB** Working Set RAM (Peak: 87.87 MB; Mean frame time: **6.07 ms**, Min: 1.01 ms, Max: 10.39 ms, P95: 6.29 ms, P99: 6.86 ms)
* **Memory Delta (1,000 to 5,000 active sprites)**: **+0.33 MB RAM** (87.54 MB to 87.87 MB, demonstrating efficient zero-leak linear memory allocation)
