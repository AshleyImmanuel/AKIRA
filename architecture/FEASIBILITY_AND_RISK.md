# AKIRA — Feasibility, Risk, and Dependency Assessment

This document fulfills the Phase 0 prerequisite defined in Section 15 of [MASTER_SPEC.md](file:///c:/Users/USER/Downloads/AKIRA_Blueprint/AKIRA_Blueprint/MASTER_SPEC.md#L138-L156). It evaluates the technical feasibility, architectural risks, and licensing obligations of the proposed AKIRA technology stack prior to committing implementation effort.

---

## 1. Executive Summary & Stack Evaluation

The proposed core engine stack consists of:
* **Engine Core**: C++20
* **Build System**: CMake (tested version: 4.4.2) with Ninja
* **Compiler Target**: Windows (MinGW-w64 GCC 16.2.0 or MSVC 2022+)
* **Editor UI**: Qt 6 / QML
* **Scripting**: C# / .NET
* **Windowing & Input**: SDL3
* **Rendering**: OpenGL 3.3 Core / 4.1 Core behind a modern graphics abstraction
* **Physics**: Box2D v3 (or v2.4.x)
* **Audio**: miniaudio

---

## 2. Technical Feasibility & Architectural Risk Analysis

### Risk 1: Qt 6 and SDL3 Coexistence (High Risk)
* **Problem**: Both Qt 6 and SDL3 encapsulate platform window management, operating system event dispatch loops, and graphics context creation. Running Qt for the editor shell while utilizing SDL3 for windowing and input creates competing message loops and context conflicts.
* **Analysis**:
  * *Option A (Embedded SDL Window)*: Creating an `SDL_Window` from a native `HWND` acquired via `QWindow::winId()`. While feasible, SDL3 events must be pumped manually or redirected through Qt's `QAbstractNativeEventFilter`, creating subtle input lag and focus issues.
  * *Option B (Separation of Concerns)*: Use Qt 6 purely for the editor application, embedding a specialized `QOpenGLWidget` / `QQuickItem` for the viewport, and reserve SDL3 strictly for the standalone exported runtime game executable.
* **Resolution**: Adopt Option B. In editor mode, Qt manages the editor window and provides a viewport surface. In exported runtime builds, Qt is stripped out completely and SDL3 manages the game window and input loop.

### Risk 2: C#/.NET Hosting & Runtime Footprint (High Risk)
* **Problem**: Hosting .NET within a native C++ engine via `hostfxr` / CoreCLR on Windows typically requires:
  1. The user to have the .NET Desktop Runtime installed globally, OR
  2. Shipping a self-contained .NET runtime alongside the game (~60 MB to 90 MB uncompressed).
  3. Environment audit: `dotnet` CLI is currently not found on the default system path in this development environment.
* **Impact on "Lighter than Godot"**: Godot's standard GDScript runtime is ~40-60 MB in total; Godot's .NET build requires the full .NET runtime and is significantly larger. Shipping .NET self-contained risks exceeding lightweight package size targets.
* **Resolution**:
  * Architect the scripting boundary behind a strict C-ABI interface (`akira_scripting_api`).
  * Implement two-tier scripting:
    * Primary Tier: C# via CoreCLR / `hostfxr` or NativeAOT for projects requiring C#.
    * Lightweight / Fallback Tier: A zero-dependency embedded interpreter (such as Luau or C++ native hot-reloading) or modular C# runtime loading, allowing non-scripted or lightweight games to export at sub-15 MB.

### Risk 3: Qt 6 Memory Footprint vs. Editor Idle Target (Medium Risk)
* **Problem**: A standard Qt 6 desktop application routinely consumes 45 MB to 80 MB of RAM at idle, driven by Qt module initialization, font engines, and QML scene graphs.
* **Mitigation**:
  * Prefer `QWidgets` over heavy QML stacks where practical for standard dockable panels to keep memory minimal.
  * Delay initialization of heavy subsystems (Sprite Studio canvas, Tile Studio buffers) until their respective workspaces are opened.
  * Measure editor idle memory at a fixed 30-second resting period against Godot 4.x editor baseline.

### Risk 4: Graphics Abstraction & Driver Portability (Low-Medium Risk)
* **Problem**: Direct OpenGL 3.3/4.1 calls across the engine tie the rendering architecture to a legacy pipeline and hinder future Vulkan/Direct3D 12/Metal backends.
* **Mitigation**:
  * Implement an explicit hardware abstraction layer (`RHI` - Render Hardware Interface) with commands for command buffers, pipeline state objects (PSOs), vertex/index buffers, uniforms, and textures.
  * The initial concrete implementation targets OpenGL 3.3 Core via GLAD/GLEW, ensuring compatibility with virtually all Windows GPUs while leaving the door open to Vulkan or Direct3D 11/12.

---

## 3. Dependency & License Matrix

The AKIRA project strictly avoids GPL contamination in exported games to ensure independent developers can distribute proprietary games freely.

| Component | Proposed Version | License Type | Exported Runtime Inclusion | License Risk & Compliance Strategy |
| :--- | :--- | :--- | :--- | :--- |
| **C++ Standard Library** | C++20 (GCC/MSVC) | Runtime Exception | Yes | Fully permissive. |
| **Qt 6** | 6.5+ LTS | LGPLv3 / Commercial | **NO** (Editor only) | LGPLv3 permits dynamic linking. No Qt DLLs or code may be linked into the exported game runtime. |
| **SDL3** | 3.x (Latest Git/Release) | zlib License | Yes (Runtime only) | Highly permissive. Source attribution required in documentation. |
| **OpenGL Loader** | GLAD 2.0 (OpenGL 3.3 Core) | MIT / Apache 2.0 | Yes | Fully permissive. |
| **Box2D** | 3.0+ / 2.4.x | MIT License | Yes | Fully permissive. Notice retained in binary credits. |
| **miniaudio** | 0.11.x (Single Header) | Public Domain / MIT-0 | Yes | No attribution strictly required, zero license conflict. |
| **stb_image / stb_image_write**| Latest | Public Domain / MIT | Yes | Zero dependency, embedded single header. |
| **nlohmann_json** | 3.11+ | MIT License | Yes (or Core) | Fast serialization for scenes and project manifests. |
| **GoogleTest** | 1.14+ | BSD-3-Clause | **NO** (Test builds only) | Fully permissive for testing. |

---

## 4. Hardware and Environment Baseline

Environment status recorded from host:
* **Operating System**: Windows (x86_64)
* **Compiler**: MinGW-w64 GCC 16.2.0 (ucrt, posix, seh)
* **Build System**: CMake 4.4.2, Ninja
* **Source Control**: Git 2.x

---

## 5. Architectural Recommendations

1. **Strict Binary Decoupling**:
   * `AkiraEditor.exe`: Qt 6 GUI + Editor Workspace + Viewport + Academy Subsystem.
   * `AkiraPlayer.exe` (or `AkiraRuntime.dll`): Standalone executable linking SDL3, RHI, Box2D, miniaudio, and Scene runtime. Zero Qt dependencies.
2. **Deterministic Workspace State**:
   * Asset serialization must use plain-text JSON (`.akira-proj`, `.scene`, `.prefab`, `.material`) with deterministic UUIDs.
3. **Execution Safety**:
   * Untrusted C# scripts must not be executed automatically on project load without an explicit user prompt.

