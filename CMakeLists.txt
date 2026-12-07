cmake_minimum_required(VERSION 3.25)
project(AKIRA VERSION 0.1.0 LANGUAGES CXX)

# Target C++20 standard
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Output directories
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")

if(WIN32)
    add_compile_definitions(NOMINMAX)
endif()

# Strict compiler warnings
if(MSVC)
    add_compile_options(/W4 /permissive- /utf-8)
else()
    add_compile_options(-Wall -Wextra -Wpedantic -Wno-unused-parameter)
endif()

if(MINGW)
    # Bundle GCC/libstdc++ runtimes statically so exported Windows executables run standalone
    add_link_options(-static -static-libgcc -static-libstdc++ $<$<CONFIG:Release>:-s>)
endif()

# ==============================================================================
# Dear ImGui Library
# ==============================================================================
add_library(ImGui STATIC
    vendor/imgui/imgui.cpp
    vendor/imgui/imgui_draw.cpp
    vendor/imgui/imgui_tables.cpp
    vendor/imgui/imgui_widgets.cpp
    vendor/imgui/backends/imgui_impl_win32.cpp
    vendor/imgui/backends/imgui_impl_opengl3.cpp
)

target_include_directories(ImGui PUBLIC
    vendor/imgui
    vendor/imgui/backends
)

if(WIN32)
    target_link_libraries(ImGui PRIVATE dwmapi)
endif()

# ==============================================================================
# AkiraCore
# ==============================================================================
add_library(AkiraCore STATIC
    engine/core/include/akira/core/Log.hpp
    engine/core/include/akira/core/Math.hpp
    engine/core/include/akira/core/Time.hpp
    engine/core/include/akira/core/UUID.hpp
    engine/core/include/akira/core/Profiler.hpp
    engine/core/include/akira/core/AssetManager.hpp
    engine/core/include/akira/core/ProjectExporter.hpp
    engine/core/src/Log.cpp
    engine/core/src/UUID.cpp
    engine/core/src/AssetManager.cpp
    engine/core/src/ProjectExporter.cpp
)

target_include_directories(AkiraCore PUBLIC
    engine/core/include
)

if(WIN32)
    target_link_libraries(AkiraCore PRIVATE psapi)
endif()

# ==============================================================================
# AkiraPlatform
# ==============================================================================
add_library(AkiraPlatform STATIC
    engine/platform/include/akira/platform/Input.hpp
    engine/platform/include/akira/platform/Window.hpp
    engine/platform/src/Window.cpp
)

target_include_directories(AkiraPlatform PUBLIC
    engine/platform/include
)

target_link_libraries(AkiraPlatform PUBLIC
    AkiraCore
)

if(WIN32)
    target_link_libraries(AkiraPlatform PRIVATE user32 gdi32)
endif()

# ==============================================================================
# AkiraRHI (OpenGL 3.3 Core Backend)
# ==============================================================================
add_library(AkiraRHI STATIC
    engine/rhi/include/akira/rhi/OpenGL.hpp
    engine/rhi/include/akira/rhi/Shader.hpp
    engine/rhi/include/akira/rhi/Texture.hpp
    engine/rhi/include/akira/rhi/Buffer.hpp
    engine/rhi/src/OpenGL.cpp
    engine/rhi/src/Shader.cpp
    engine/rhi/src/Texture.cpp
    engine/rhi/src/Buffer.cpp
)

target_include_directories(AkiraRHI PUBLIC
    engine/rhi/include
)

target_link_libraries(AkiraRHI PUBLIC
    AkiraCore
)

if(WIN32)
    target_link_libraries(AkiraRHI PRIVATE opengl32 gdi32 user32)
endif()

# ==============================================================================
# AkiraRenderer (2D Sprite, Animation, Tilemap, Studio, Debugger)
# ==============================================================================
add_library(AkiraRenderer STATIC
    engine/renderer/include/akira/renderer/SpriteRenderer.hpp
    engine/renderer/include/akira/renderer/Animation.hpp
    engine/renderer/include/akira/renderer/Tilemap.hpp
    engine/renderer/include/akira/renderer/SpriteStudio.hpp
    engine/renderer/include/akira/renderer/Debugger.hpp
    engine/renderer/src/SpriteRenderer.cpp
    engine/renderer/src/Animation.cpp
    engine/renderer/src/Tilemap.cpp
    engine/renderer/src/SpriteStudio.cpp
    engine/renderer/src/Debugger.cpp
)

target_include_directories(AkiraRenderer PUBLIC
    engine/renderer/include
)

target_link_libraries(AkiraRenderer PUBLIC
    AkiraCore
    AkiraRHI
)

# ==============================================================================
# AkiraScene (Entity-Component-System and JSON Serialization)
# ==============================================================================
add_library(AkiraScene STATIC
    engine/scene/include/akira/scene/Components.hpp
    engine/scene/include/akira/scene/Entity.hpp
    engine/scene/include/akira/scene/Scene.hpp
    engine/scene/include/akira/scene/SceneSerializer.hpp
    engine/scene/include/akira/scene/Prefab.hpp
    engine/scene/src/Entity.cpp
    engine/scene/src/Scene.cpp
    engine/scene/src/SceneSerializer.cpp
    engine/scene/src/Prefab.cpp
)

target_include_directories(AkiraScene PUBLIC
    engine/scene/include
)

target_link_libraries(AkiraScene PUBLIC
    AkiraCore
    AkiraRenderer
)

# ==============================================================================
# AkiraPhysics (2D Rigidbodies, AABB Colliders, Gravity, Triggers)
# ==============================================================================
add_library(AkiraPhysics STATIC
    engine/physics/include/akira/physics/PhysicsEngine2D.hpp
    engine/physics/src/PhysicsEngine2D.cpp
)

target_include_directories(AkiraPhysics PUBLIC
    engine/physics/include
)

target_link_libraries(AkiraPhysics PUBLIC
    AkiraCore
    AkiraScene
)

# ==============================================================================
# AkiraAudio (Sound Effects and Music Synthesizer)
# ==============================================================================
add_library(AkiraAudio STATIC
    engine/audio/include/akira/audio/AudioEngine.hpp
    engine/audio/src/AudioEngine.cpp
)

target_include_directories(AkiraAudio PUBLIC
    engine/audio/include
)

target_link_libraries(AkiraAudio PUBLIC
    AkiraCore
)

if(WIN32)
    target_link_libraries(AkiraAudio PRIVATE winmm)
endif()

# ==============================================================================
# AkiraScripting (C-ABI Scripting Boundary and Host)
# ==============================================================================
add_library(AkiraScripting STATIC
    engine/scripting/include/akira/scripting/ScriptEngine.hpp
    engine/scripting/src/ScriptEngine.cpp
)

target_include_directories(AkiraScripting PUBLIC
    engine/scripting/include
)

target_link_libraries(AkiraScripting PUBLIC
    AkiraCore
    AkiraScene
    AkiraPlatform
    AkiraAudio
)

# ==============================================================================
# AkiraAcademy (Curriculum, Offline Bookmarks, Capstone Generator)
# ==============================================================================
add_library(AkiraAcademy STATIC
    engine/academy/include/akira/academy/AcademyEngine.hpp
    engine/academy/src/AcademyEngine.cpp
)

target_include_directories(AkiraAcademy PUBLIC
    engine/academy/include
)

target_link_libraries(AkiraAcademy PUBLIC
    AkiraCore
    AkiraScene
)

# ==============================================================================
# AkiraVerticalSlice Executable (Functional Alpha Runtime)
# ==============================================================================
add_executable(AkiraVerticalSlice
    runtime/src/main.cpp
)

target_link_libraries(AkiraVerticalSlice PRIVATE
    AkiraAcademy
    AkiraScripting
    AkiraAudio
    AkiraPhysics
    AkiraScene
    AkiraRenderer
    AkiraPlatform
)

# ==============================================================================
# AkiraEditor Executable (Interactive Desktop Editor Environment)
# ==============================================================================
add_executable(AkiraEditor
    editor/src/main.cpp
    editor/src/EditorLayer.cpp
)

target_include_directories(AkiraEditor PRIVATE
    editor/include
)

target_link_libraries(AkiraEditor PRIVATE
    ImGui
    AkiraAcademy
    AkiraScripting
    AkiraAudio
    AkiraPhysics
    AkiraScene
    AkiraRenderer
    AkiraPlatform
)

# ==============================================================================
# AkiraBenchmark Executable (Performance Stress Test)
# ==============================================================================
add_executable(AkiraBenchmark
    benchmarks/src/MainBenchmark.cpp
)

target_link_libraries(AkiraBenchmark PRIVATE
    AkiraRenderer
    AkiraPlatform
    AkiraCore
)

# ==============================================================================
# Unit & Integration Tests
# ==============================================================================
enable_testing()

# 1. Math, Vector, Matrix Tests
add_executable(AkiraCoreTests tests/src/TestMath.cpp)
target_link_libraries(AkiraCoreTests PRIVATE AkiraCore)
add_test(NAME AkiraCoreTests COMMAND AkiraCoreTests)

# 2. Scene ECS and JSON Serialization Tests
add_executable(AkiraSceneTests tests/src/TestScene.cpp)
target_link_libraries(AkiraSceneTests PRIVATE AkiraScene)
add_test(NAME AkiraSceneTests COMMAND AkiraSceneTests)

# 3. Prefab Serialization and Instantiation Tests
add_executable(AkiraPrefabTests tests/src/TestPrefab.cpp)
target_link_libraries(AkiraPrefabTests PRIVATE AkiraScene)
add_test(NAME AkiraPrefabTests COMMAND AkiraPrefabTests)
set_tests_properties(AkiraPrefabTests PROPERTIES WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}")

# 3. 2D Physics and Collision Tests
add_executable(AkiraPhysicsTests tests/src/TestPhysics.cpp)
target_link_libraries(AkiraPhysicsTests PRIVATE AkiraPhysics)
add_test(NAME AkiraPhysicsTests COMMAND AkiraPhysicsTests)

# 4. Academy Curriculum and Capstone Tests
add_executable(AkiraAcademyTests tests/src/TestAcademy.cpp)
target_link_libraries(AkiraAcademyTests PRIVATE AkiraAcademy)
add_test(NAME AkiraAcademyTests COMMAND AkiraAcademyTests)

# 5. Project Exporter Tests
add_executable(AkiraExporterTests tests/src/TestExporter.cpp)
target_link_libraries(AkiraExporterTests PRIVATE AkiraCore)
add_test(NAME AkiraExporterTests COMMAND AkiraExporterTests)
set_tests_properties(AkiraExporterTests PROPERTIES WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}")

# 6. C-ABI Scripting Tests
add_executable(AkiraScriptingTests tests/src/TestScripting.cpp)
target_link_libraries(AkiraScriptingTests PRIVATE AkiraScripting)
add_test(NAME AkiraScriptingTests COMMAND AkiraScriptingTests)

# 7. RHI Texture / BMP Decoding Tests
add_executable(AkiraRHITests tests/src/TestRHI.cpp)
target_link_libraries(AkiraRHITests PRIVATE AkiraRHI)
add_test(NAME AkiraRHITests COMMAND AkiraRHITests)

# 8. Renderer Subsystems (SpriteStudio, Tilemap, Animation) Tests
add_executable(AkiraRendererTests tests/src/TestRenderer.cpp)
target_link_libraries(AkiraRendererTests PRIVATE AkiraRenderer)
add_test(NAME AkiraRendererTests COMMAND AkiraRendererTests)

# 9. Audio Synthesizer and Volume Control Tests
add_executable(AkiraAudioTests tests/src/TestAudio.cpp)
target_link_libraries(AkiraAudioTests PRIVATE AkiraAudio)
add_test(NAME AkiraAudioTests COMMAND AkiraAudioTests)

# 9. Full Simulation Vertical Slice Test
add_test(NAME AkiraVerticalSliceTest COMMAND AkiraVerticalSlice --test-mode)
set_tests_properties(AkiraVerticalSliceTest PROPERTIES WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}")

# 10. Interactive Desktop Editor Test
add_test(NAME AkiraEditorTest COMMAND AkiraEditor --test-mode)
set_tests_properties(AkiraEditorTest PROPERTIES WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}")
