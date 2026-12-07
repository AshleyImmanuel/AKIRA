#include "akira/core/Log.hpp"
#include "akira/core/Math.hpp"
#include "akira/core/Time.hpp"
#include "akira/core/AssetManager.hpp"
#include "akira/platform/Window.hpp"
#include "akira/rhi/OpenGL.hpp"
#include "akira/rhi/Texture.hpp"
#include "akira/renderer/SpriteRenderer.hpp"
#include "akira/scene/Scene.hpp"
#include "akira/scene/SceneSerializer.hpp"
#include "akira/physics/PhysicsEngine2D.hpp"
#include "akira/audio/AudioEngine.hpp"
#include "akira/scripting/ScriptEngine.hpp"
#include "akira/editor/EditorLayer.hpp"

#include "imgui.h"
#include "backends/imgui_impl_win32.h"

#include <iostream>
#include <fstream>
#include <vector>
#include <filesystem>
#include <string_view>
#include <charconv>
#include <cmath>
#include <cstring>

using namespace akira;

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

namespace {

class EditorPlayerController : public scripting::ScriptInstance {
public:
    void OnUpdate(float /*deltaTime*/) override {
        scene::Entity player = GetEntity();
        if (!player.IsValid() || !player.HasComponent<scene::Rigidbody2DComponent>()) return;

        uint64_t id = static_cast<uint64_t>(player.GetUUID());
        float vx = 0.0f;
        float vy = 0.0f;
        scripting::Akira_Entity_GetVelocity(id, &vx, &vy);

        if (scripting::Akira_Input_IsKeyDown(static_cast<int>(platform::KeyCode::A)) ||
            scripting::Akira_Input_IsKeyDown(static_cast<int>(platform::KeyCode::Left))) {
            vx = -220.0f;
        } else if (scripting::Akira_Input_IsKeyDown(static_cast<int>(platform::KeyCode::D)) ||
                   scripting::Akira_Input_IsKeyDown(static_cast<int>(platform::KeyCode::Right))) {
            vx = 220.0f;
        } else {
            vx *= 0.85f;
        }

        if ((scripting::Akira_Input_IsKeyDown(static_cast<int>(platform::KeyCode::Space)) ||
             scripting::Akira_Input_IsKeyDown(static_cast<int>(platform::KeyCode::W)) ||
             scripting::Akira_Input_IsKeyDown(static_cast<int>(platform::KeyCode::Up))) &&
            std::abs(vy) < 2.0f) {
            vy = 420.0f;
            audio::AudioEngine::PlayEffect(audio::SoundEffect::Jump);
        }

        scripting::Akira_Entity_SetVelocity(id, vx, vy);
    }
};

} // namespace

static void BuildDefaultPlatformerLevel(scene::Scene& scene) {
    // Player Entity
    scene::Entity player = scene.CreateEntity("Player");
    auto& pt = player.GetComponent<scene::TransformComponent>();
    pt.position = {0.0f, -40.0f};
    pt.scale = {48.0f, 48.0f};

    auto& pRb = player.AddComponent<scene::Rigidbody2DComponent>();
    pRb.type = scene::RigidbodyType::Dynamic;
    pRb.mass = 1.0f;
    pRb.gravityScale = 1.0f;
    pRb.fixedRotation = true;

    auto& pBc = player.AddComponent<scene::BoxCollider2DComponent>();
    pBc.size = {48.0f, 48.0f};

    player.AddComponent<scene::SpriteRendererComponent>(core::Color4{0.2f, 0.6f, 1.0f, 1.0f});
    player.AddComponent<scene::ScriptComponent>("PlayerController");

    // Ground Platform
    scene::Entity ground = scene.CreateEntity("Ground");
    auto& gt = ground.GetComponent<scene::TransformComponent>();
    gt.position = {0.0f, -140.0f};
    gt.scale = {960.0f, 60.0f};

    ground.AddComponent<scene::Rigidbody2DComponent>(scene::RigidbodyType::Static);
    auto& gBc = ground.AddComponent<scene::BoxCollider2DComponent>();
    gBc.size = {960.0f, 60.0f};
    ground.AddComponent<scene::SpriteRendererComponent>(core::Color4{0.25f, 0.55f, 0.35f, 1.0f});

    // Floating Platform
    scene::Entity plat1 = scene.CreateEntity("Platform1");
    auto& p1t = plat1.GetComponent<scene::TransformComponent>();
    p1t.position = {-180.0f, -10.0f};
    p1t.scale = {140.0f, 20.0f};

    plat1.AddComponent<scene::Rigidbody2DComponent>(scene::RigidbodyType::Static);
    auto& p1Bc = plat1.AddComponent<scene::BoxCollider2DComponent>();
    p1Bc.size = {140.0f, 20.0f};
    plat1.AddComponent<scene::SpriteRendererComponent>(core::Color4{0.3f, 0.65f, 0.45f, 1.0f});

    // Collectible Gem (Trigger)
    scene::Entity gem = scene.CreateEntity("Gem");
    auto& gemT = gem.GetComponent<scene::TransformComponent>();
    gemT.position = {-180.0f, 40.0f};
    gemT.scale = {24.0f, 24.0f};

    auto& gemBc = gem.AddComponent<scene::BoxCollider2DComponent>();
    gemBc.size = {24.0f, 24.0f};
    gemBc.isTrigger = true;
    gem.AddComponent<scene::SpriteRendererComponent>(core::Color4{1.0f, 0.85f, 0.1f, 1.0f});

    // Hazard Spikes (Trigger)
    scene::Entity spikes = scene.CreateEntity("Spikes");
    auto& spkT = spikes.GetComponent<scene::TransformComponent>();
    spkT.position = {140.0f, -100.0f};
    spkT.scale = {64.0f, 20.0f};

    auto& spkBc = spikes.AddComponent<scene::BoxCollider2DComponent>();
    spkBc.size = {64.0f, 20.0f};
    spkBc.isTrigger = true;
    spikes.AddComponent<scene::SpriteRendererComponent>(core::Color4{0.9f, 0.2f, 0.2f, 1.0f});

    // Goal Portal (Trigger)
    scene::Entity goal = scene.CreateEntity("Goal");
    auto& goalT = goal.GetComponent<scene::TransformComponent>();
    goalT.position = {360.0f, -70.0f};
    goalT.scale = {40.0f, 80.0f};

    auto& goalBc = goal.AddComponent<scene::BoxCollider2DComponent>();
    goalBc.size = {40.0f, 80.0f};
    goalBc.isTrigger = true;
    goal.AddComponent<scene::SpriteRendererComponent>(core::Color4{0.3f, 0.85f, 0.95f, 1.0f});
}

int main(int argc, char* argv[]) {
    // 0. Automatically resolve working directory to AKIRA root
    core::AssetManager::EnsureProjectRootWorkingDir();

    core::Logger::Info("=================================================");
    core::Logger::Info("AKIRA Engine — Native Desktop Editor Environment");
    core::Logger::Info("Target: Windows x86_64 | OpenGL 3.3 Core | C++20");
    core::Logger::Info("=================================================");

    bool testMode = false;
    uint32_t maxTestFrames = 60;
    std::string screenshotPath;

    for (int i = 1; i < argc; ++i) {
        std::string_view arg(argv[i]);
        if (arg == "--test-mode") {
            testMode = true;
            core::Logger::Info("Editor test mode enabled: Will run {} frames and exit cleanly", maxTestFrames);
        } else if (arg == "--frames" && i + 1 < argc) {
            testMode = true;
            std::from_chars(argv[i + 1], argv[i + 1] + std::strlen(argv[i + 1]), maxTestFrames);
            i++;
        } else if (arg == "--screenshot" && i + 1 < argc) {
            screenshotPath = argv[++i];
        } else if (arg == "--help") {
            std::cout << "AKIRA Engine Native Editor\n"
                      << "Usage:\n"
                      << "  AkiraEditor [options]\n\n"
                      << "Options:\n"
                      << "  --test-mode              Run for 60 frames and exit cleanly with code 0\n"
                      << "  --frames <count>         Run for <count> frames and exit\n"
                      << "  --screenshot <path.bmp>  Capture editor framebuffer before exit\n"
                      << "  --help                   Display this information\n";
            return 0;
        }
    }

    // 1. Initialize Audio Engine
    audio::AudioEngine::Initialize();

    // 2. Initialize Native Window
    platform::WindowConfig config;
    config.title = "AKIRA Engine — Integrated Development Environment";
    config.width = 1280;
    config.height = 720;
    config.vsync = true;
    config.resizable = true;

    platform::Window window(config);
    if (!window.Initialize()) {
        core::Logger::Error("Failed to initialize editor window");
        return 1;
    }

    // Hook ImGui Win32 message dispatcher
    window.SetMessageHook([](HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) -> bool {
        return ImGui_ImplWin32_WndProcHandler(hwnd, msg, wParam, lParam) != 0;
    });

    // 3. Initialize OpenGL Core Context
    HGLRC glContext = nullptr;
    if (!rhi::CreateOpenGLCoreContext(window.GetHDC(), glContext, 3, 3)) {
        core::Logger::Error("Failed to initialize OpenGL 3.3 Core context");
        return 1;
    }

    // 4. Initialize 2D Sprite Renderer
    renderer::SpriteRenderer renderer;
    if (!renderer.Initialize()) {
        core::Logger::Error("Failed to initialize SpriteRenderer");
        rhi::DestroyOpenGLContext(window.GetHDC(), glContext);
        return 1;
    }

    // 5. Initialize Editor UI Layer
    editor::EditorLayer editorLayer;
    if (!editorLayer.Initialize(window.GetHWND())) {
        core::Logger::Error("Failed to initialize Editor UI Layer");
        renderer.Shutdown();
        rhi::DestroyOpenGLContext(window.GetHDC(), glContext);
        return 1;
    }

    // 6. Load Initial Scene (First Steps Platformer)
    scene::Scene activeScene;
    physics::PhysicsEngine2D physics;
    physics.SetGravity({0.0f, -980.0f});

    scripting::ScriptEngine::Initialize(&activeScene, &window);
    scripting::ScriptEngine::RegisterScriptClass("PlayerController", []() {
        return std::make_unique<EditorPlayerController>();
    });

    physics.SetOnTriggerEnter([&](const physics::CollisionEvent& ev) {
        scene::Entity a = activeScene.FindEntityByUUID(ev.entityA);
        scene::Entity b = activeScene.FindEntityByUUID(ev.entityB);
        if (!a.IsValid() || !b.IsValid()) return;
        if (a.GetTag() != "Player" && b.GetTag() != "Player") return;

        scene::Entity other = (a.GetTag() == "Player") ? b : a;
        scene::Entity player = (a.GetTag() == "Player") ? a : b;

        const std::string& otherTag = other.GetTag();
        if (otherTag == "Gem" || otherTag == "CollectibleGem") {
            audio::AudioEngine::PlayEffect(audio::SoundEffect::Collect);
            editor::EditorLayer::PushLog("Collected Gem in Editor Play Mode!", 0);
            activeScene.DestroyEntity(other);
        } else if (otherTag == "Spikes" || otherTag == "HazardSpikes") {
            audio::AudioEngine::PlayEffect(audio::SoundEffect::HazardHit);
            editor::EditorLayer::PushLog("Hit hazard in Editor Play Mode! Respawning...", 1);
            player.GetComponent<scene::TransformComponent>().position = {0.0f, -40.0f};
            if (player.HasComponent<scene::Rigidbody2DComponent>()) {
                player.GetComponent<scene::Rigidbody2DComponent>().linearVelocity = {0.0f, 0.0f};
            }
        } else if (otherTag == "Goal" || otherTag == "GoalExit") {
            audio::AudioEngine::PlayEffect(audio::SoundEffect::LevelWin);
            editor::EditorLayer::PushLog("Reached Goal in Editor Play Mode! Victory!", 0);
        }
    });

    scene::SceneSerializer serializer(&activeScene);
    if (std::filesystem::exists("projects/FirstSteps/Scenes/FirstSteps.scene")) {
        serializer.Deserialize("projects/FirstSteps/Scenes/FirstSteps.scene");
        core::Logger::Info("Loaded First Steps platformer scene into editor");
    }

    if (activeScene.GetEntityCount() == 0) {
        BuildDefaultPlatformerLevel(activeScene);
        core::Logger::Info("Populated active scene with default First Steps platformer geometry");
    }

    if (scene::Entity initialPlayer = activeScene.FindEntityByTag("Player"); initialPlayer.IsValid()) {
        editorLayer.SetSelectedEntity(initialPlayer);
    }

    core::Timer timer;
    core::Logger::Info("Entering editor main loop.");

    // 7. Editor Main Loop
    while (window.PollEvents()) {
        float dt = timer.Tick();
        if (dt > 0.05f) dt = 0.05f;

        uint32_t w = window.GetWidth();
        uint32_t h = window.GetHeight();

        float leftW = editorLayer.GetLeftPanelWidth();
        float rightW = editorLayer.GetRightPanelWidth();
        float bottomH = editorLayer.GetBottomPanelHeight();
        float topH = editorLayer.GetTopOffset() + editorLayer.GetViewportToolstripHeight();
        float statusH = editorLayer.GetStatusBarHeight();

        float vpW = static_cast<float>(w) - leftW - rightW;
        float vpH = static_cast<float>(h) - topH - bottomH - statusH;
        if (vpW < 100.0f) vpW = 100.0f;
        if (vpH < 100.0f) vpH = 100.0f;

        uint32_t glX = static_cast<uint32_t>(leftW);
        uint32_t glY = static_cast<uint32_t>(bottomH + statusH);
        uint32_t glW = static_cast<uint32_t>(vpW);
        uint32_t glH = static_cast<uint32_t>(vpH);

        // If PlayMode is active in editor, run scripts (with fallback controls) & step physics
        if (editorLayer.IsPlayMode()) {
            if (scripting::ScriptEngine::GetActiveInstanceCount() > 0) {
                scripting::ScriptEngine::OnSceneUpdate(activeScene, dt);
            } else {
                scene::Entity player = activeScene.FindEntityByTag("Player");
                if (player.IsValid() && player.HasComponent<scene::Rigidbody2DComponent>()) {
                    auto& rb = player.GetComponent<scene::Rigidbody2DComponent>();
                    float moveSpeed = 220.0f;
                    if (window.IsKeyDown(platform::KeyCode::A) || window.IsKeyDown(platform::KeyCode::Left)) {
                        rb.linearVelocity.x = -moveSpeed;
                    } else if (window.IsKeyDown(platform::KeyCode::D) || window.IsKeyDown(platform::KeyCode::Right)) {
                        rb.linearVelocity.x = moveSpeed;
                    } else {
                        rb.linearVelocity.x *= 0.85f;
                    }

                    if ((window.IsKeyDown(platform::KeyCode::Space) || window.IsKeyDown(platform::KeyCode::W) || window.IsKeyDown(platform::KeyCode::Up)) && std::abs(rb.linearVelocity.y) < 2.0f) {
                        rb.linearVelocity.y = 420.0f;
                        audio::AudioEngine::PlayEffect(audio::SoundEffect::Jump);
                    }
                }
            }

            physics.Step(activeScene, dt);
        } else {
            physics.ResetState();
        }

        editorLayer.HandleInput(activeScene, glW, glH);
        core::Mat4 projection = editorLayer.GetCameraProjection(glW, glH);

        // 1. Clear base window background
        renderer.SetViewport(0, 0, w, h);
        renderer.Clear(core::Color4{0.10f, 0.11f, 0.13f, 1.0f});

        // 2. Render Scene Pass strictly within the central 2D Viewport dock
        if (editorLayer.GetCurrentWorkspace() == editor::WorkspaceMode::TwoD) {
            renderer.SetViewport(glX, glY, glW, glH);
            renderer.SetScissor(glX, glY, glW, glH);

            rhi::glClearColor(0.125f, 0.137f, 0.165f, 1.0f);
            rhi::glClear(rhi::GL_COLOR_BUFFER_BIT);

            renderer.ResetStats();
            renderer.Begin(projection);
            editorLayer.RenderSceneBackdrop(renderer, glW, glH);
            editorLayer.RenderSceneEntities(activeScene, renderer);
            editorLayer.RenderSceneGizmos(activeScene, renderer);
            renderer.End();

            renderer.DisableScissor();
        }

        // 3. Render Editor UI Overlays across the full window
        renderer.SetViewport(0, 0, w, h);
        editorLayer.BeginFrame();
        editorLayer.RenderUI(activeScene, renderer, dt);
        editorLayer.EndFrame();

        window.SwapBuffers();

        if (testMode && timer.FrameCount() >= maxTestFrames) {
            if (!screenshotPath.empty() && w > 0 && h > 0) {
                std::vector<uint8_t> pixels(static_cast<size_t>(w) * h * 4, 0);
                rhi::glReadPixels(0, 0, static_cast<rhi::GLsizei>(w), static_cast<rhi::GLsizei>(h),
                                  rhi::GL_RGBA, rhi::GL_UNSIGNED_BYTE, pixels.data());
                std::filesystem::path outBmp(screenshotPath);
                std::error_code ec;
                if (outBmp.has_parent_path()) std::filesystem::create_directories(outBmp.parent_path(), ec);
                std::ofstream f(outBmp, std::ios::binary);
                if (f.is_open()) {
                    uint32_t dataSize = w * h * 4;
                    uint32_t fileSize = 54 + dataSize;
                    auto w16 = [&](uint16_t v) {
                        uint8_t b[2] = {static_cast<uint8_t>(v & 0xFF), static_cast<uint8_t>((v >> 8) & 0xFF)};
                        f.write(reinterpret_cast<const char*>(b), 2);
                    };
                    auto w32 = [&](uint32_t v) {
                        uint8_t b[4] = {static_cast<uint8_t>(v & 0xFF), static_cast<uint8_t>((v >> 8) & 0xFF),
                                        static_cast<uint8_t>((v >> 16) & 0xFF), static_cast<uint8_t>((v >> 24) & 0xFF)};
                        f.write(reinterpret_cast<const char*>(b), 4);
                    };
                    f.write("BM", 2); w32(fileSize); w16(0); w16(0); w32(54);
                    w32(40); w32(w); w32(h); w16(1); w16(32); w32(0); w32(dataSize);
                    w32(2835); w32(2835); w32(0); w32(0);
                    for (size_t i = 0; i < dataSize; i += 4) {
                        uint8_t bgra[4] = {pixels[i + 2], pixels[i + 1], pixels[i + 0], 255};
                        f.write(reinterpret_cast<const char*>(bgra), 4);
                    }
                    core::Logger::Info("Captured editor screenshot: {}", outBmp.string());
                }
            }
            core::Logger::Info("Editor test mode completed {} frames successfully", timer.FrameCount());
            break;
        }
    }

    // 8. Clean Teardown
    core::Logger::Info("Releasing editor resources...");
    scripting::ScriptEngine::Shutdown();
    editorLayer.Shutdown();
    renderer.Shutdown();
    audio::AudioEngine::Shutdown();
    rhi::DestroyOpenGLContext(window.GetHDC(), glContext);
    window.Close();

    core::Logger::Info("AKIRA Editor shut down cleanly. Result: SUCCESS.");
    return 0;
}
