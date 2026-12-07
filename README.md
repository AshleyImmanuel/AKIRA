# AKIRA — Native 2D Game Engine & Desktop IDE

AKIRA is a lightweight, native, Windows-first 2D game engine and integrated development environment built with C++20 and modern OpenGL 3.3 Core. It is offline-first, local-project oriented, and requires no accounts, subscriptions, or cloud dependencies.

---

## Key Achievements & Benchmarks

AKIRA was engineered to validate the *"lighter than Godot"* design target through empirical measurements captured on host hardware:

* **Standalone Runtime Binary (`AkiraVerticalSlice.exe`)**: **~2.11 MB** (2,213,376 bytes, static-linked stripped Windows Release build with zero external MinGW/Qt DLLs; vs. ~45 MB to 75 MB in Godot 4).
* **Visual Desktop Editor (`AkiraEditor.exe`)**: **~3.41 MB** (3,576,832 bytes, static-linked stripped Windows Release build with zero external MinGW/Qt DLLs; vs. ~150 MB in Godot 4).
* **Cold Startup Latency**: **104.98 ms** to first rendered frame.
* **Initial Working Set RAM**: **86.93 MB**.
* **Sprite Throughput & Memory Under Load**:
  * **1,000 dynamic moving sprites**: **167.69 FPS** (5.96 ms mean frame time, 87.54 MB RAM).
  * **5,000 dynamic moving sprites**: **164.80 FPS** (6.07 ms mean frame time, **87.87 MB RAM**, **+0.33 MB** delta from 1,000 sprites).
* **Automated Test Coverage**: **12/12 test suites passing 100%** (`AkiraCoreTests`, `AkiraSceneTests`, `AkiraPrefabTests`, `AkiraPhysicsTests`, `AkiraAcademyTests`, `AkiraExporterTests`, `AkiraScriptingTests`, `AkiraRHITests`, `AkiraRendererTests`, `AkiraAudioTests`, `AkiraVerticalSliceTest`, `AkiraEditorTest`).

See [architecture/PERFORMANCE_AND_LIGHTWEIGHTNESS.md](file:///c:/Users/USER/Downloads/AKIRA_Blueprint/AKIRA_Blueprint/architecture/PERFORMANCE_AND_LIGHTWEIGHTNESS.md) and [`benchmarks/akira_benchmark_report.json`](file:///c:/Users/USER/Downloads/AKIRA_Blueprint/AKIRA_Blueprint/benchmarks/akira_benchmark_report.json).

---

## Subsystem Architecture

* **AkiraCore**: C++20 `std::format` logging, 2D vector/matrix math, high-resolution profiler with memory tracking, 64-bit random UUID generator, Asset Manager with `.akira/asset_manifest.json`, and Project Exporter.
* **AkiraPlatform**: Native Win32 windowing with message dispatch, screen centering, resizing, and real-time input polling.
* **AkiraRHI**: Modern OpenGL 3.3 Core profile context creation (`wglCreateContextAttribsARB`), dynamic function loader, GLSL shader compiler with diagnostics, nearest-neighbor 2D texture manager with procedural pixel art generator, and VAO/VBO/EBO buffer management.
* **AkiraRenderer**: 2D batched sprite renderer, frame-based Animation Player, Tilemap painter with auto-collider generation, Sprite Studio pixel drawing canvas, and wireframe collider debugger.
* **AkiraScene**: Compositional Entity-Component-System with `Transform`, `SpriteRenderer`, `Camera2D`, `Rigidbody2D`, `BoxCollider2D`, `Script`, `Tag`, and `ID` components. Bidirectional JSON Scene Serializer (`.scene`) and Prefab system (`.prefab`).
* **AkiraPhysics**: 2D physics engine simulating gravity, velocity integration, AABB vs. AABB contact resolution with restitution impulses, trigger volume detection, and transform synchronization.
* **AkiraAudio**: Procedural PCM sound synthesizer producing Jump, Collect, HazardHit, and LevelWin effects in memory via Win32 audio.
* **AkiraScripting**: Native C-ABI interop binding table and lifecycle hooks (`OnCreate`, `OnUpdate`, `OnDestroy`).
* **AkiraAcademy**: Permanent offline learning engine managing Lessons 0 through 8, stable concept IDs (`namespace.concept_name`), offline bookmarking, and local progress persistence.
* **AkiraEditor**: Interactive desktop IDE with Scene Hierarchy, live property Inspector, simulation Toolbar (`[PLAY]`/`[PAUSE]`/`[STOP]`), embedded Sprite Studio, Academy browser, and one-click Standalone Exporter.

---

## Building and Running

### Prerequisites
* Windows 10/11 (x86_64)
* MinGW-w64 GCC 16.2.0+ (or MSVC 2022+)
* CMake 3.25+ (installed: 4.4.2)
* Ninja

### Build Instructions
```powershell
# 1. Configure Release build
cmake -B build -G "Ninja" -DCMAKE_BUILD_TYPE=Release

# 2. Compile all targets
cmake --build build

# 3. Run complete automated test suite (12 test suites)
ctest --test-dir build --output-on-failure
```

### Launch Applications
```powershell
# Launch the interactive visual desktop editor
.\build\bin\AkiraEditor.exe

# Launch the standalone game runtime
.\build\bin\AkiraVerticalSlice.exe

# Run the standardized hardware benchmark stress test
.\build\bin\AkiraBenchmark.exe

# Run the exported standalone Windows game
.\exports\FirstSteps_Windows\First Steps.exe
```

---

## Documentation Links

* [MASTER_SPEC.md](file:///c:/Users/USER/Downloads/AKIRA_Blueprint/AKIRA_Blueprint/MASTER_SPEC.md): Master Product and Engineering Specification.
* [ACADEMY_CURRICULUM.md](file:///c:/Users/USER/Downloads/AKIRA_Blueprint/AKIRA_Blueprint/academy/ACADEMY_CURRICULUM.md): Beginner learning path and "First Steps" platformer capstone.
* [FEASIBILITY_AND_RISK.md](file:///c:/Users/USER/Downloads/AKIRA_Blueprint/AKIRA_Blueprint/architecture/FEASIBILITY_AND_RISK.md): Technical feasibility, licensing matrix, and risk mitigation.
* [MODULE_ARCHITECTURE.md](file:///c:/Users/USER/Downloads/AKIRA_Blueprint/AKIRA_Blueprint/architecture/MODULE_ARCHITECTURE.md): Module hierarchy, sequence diagrams, and milestones.
* [PERFORMANCE_AND_LIGHTWEIGHTNESS.md](file:///c:/Users/USER/Downloads/AKIRA_Blueprint/AKIRA_Blueprint/architecture/PERFORMANCE_AND_LIGHTWEIGHTNESS.md): Benchmark protocol and empirical measurements.
