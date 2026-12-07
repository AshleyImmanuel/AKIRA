#include "akira/core/Log.hpp"
#include "akira/core/Math.hpp"
#include "akira/core/Time.hpp"
#include "akira/core/AssetManager.hpp"
#include "akira/platform/Window.hpp"
#include "akira/rhi/OpenGL.hpp"
#include "akira/rhi/Texture.hpp"
#include "akira/renderer/SpriteRenderer.hpp"
#include "akira/renderer/Animation.hpp"
#include "akira/renderer/Debugger.hpp"
#include "akira/scene/Scene.hpp"
#include "akira/physics/PhysicsEngine2D.hpp"
#include "akira/audio/AudioEngine.hpp"
#include "akira/academy/AcademyEngine.hpp"

#include <iostream>
#include <string_view>
#include <charconv>

using namespace akira;

int main(int argc, char* argv[]) {
    core::AssetManager::EnsureProjectRootWorkingDir();

    core::Logger::Info("=================================================");
    core::Logger::Info("AKIRA Engine — Full Functional Alpha Runtime");
    core::Logger::Info("Target: Windows x86_64 | OpenGL 3.3 Core | C++20");
    core::Logger::Info("=================================================");

    bool testMode = false;
    uint32_t maxTestFrames = 60;

    for (int i = 1; i < argc; ++i) {
        std::string_view arg(argv[i]);
        if (arg == "--test-mode") {
            testMode = true;
            core::Logger::Info("Test mode enabled: Will run {} frames and exit cleanly", maxTestFrames);
        } else if (arg == "--frames" && i + 1 < argc) {
            testMode = true;
            std::from_chars(argv[i + 1], argv[i + 1] + strlen(argv[i + 1]), maxTestFrames);
            i++;
            core::Logger::Info("Benchmark frame limit set to: {}", maxTestFrames);
        } else if (arg == "--help") {
            std::cout << "AKIRA Engine Functional Alpha Runtime\n"
                      << "Usage:\n"
                      << "  AkiraVerticalSlice [options]\n\n"
                      << "Options:\n"
                      << "  --test-mode         Run for 60 frames and exit cleanly with code 0\n"
                      << "  --frames <count>    Run for <count> frames and exit\n"
                      << "  --help              Display this information\n";
            return 0;
        }
    }

    // 1. Initialize Audio Engine
    audio::AudioEngine::Initialize();

    // 2. Initialize Window
    platform::WindowConfig config;
    config.title = "AKIRA Engine — First Steps [Functional Alpha]";
    config.width = 960;
    config.height = 540;
    config.vsync = true;
    config.resizable = true;

    platform::Window window(config);
    if (!window.Initialize()) {
        core::Logger::Error("Failed to initialize native window");
        return 1;
    }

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

    // 5. Initialize Procedural Textures & Animations
    rhi::Texture2D heroTexture = rhi::Texture2D::CreateProceduralCharacter();
    rhi::Texture2D gridTexture = rhi::Texture2D::CreateProceduralCheckerboard(64, 8);

    renderer::AnimationPlayer animPlayer;
    renderer::AnimationClip idleClip("Idle", true);
    idleClip.AddFrame({{0.0f, 0.0f}, {1.0f, 1.0f}, 0.25f, ""});
    idleClip.AddFrame({{0.0f, 0.0f}, {1.0f, 1.0f}, 0.25f, ""});
    animPlayer.AddClip(idleClip);
    animPlayer.Play("Idle");

    // 6. Build First Steps Platformer Scene
    scene::Scene scene;
    physics::PhysicsEngine2D physics;
    physics.SetGravity({0.0f, -980.0f});

    // Player Entity
    scene::Entity player = scene.CreateEntity("Player");
    auto& pt = player.GetComponent<scene::TransformComponent>();
    pt.position = {0.0f, -40.0f};
    pt.scale = {48.0f, 48.0f};

    auto& pRb = player.AddComponent<scene::Rigidbody2DComponent>();
    pRb.type = scene::RigidbodyType::Dynamic;
    pRb.mass = 1.0f;
    pRb.gravityScale = 1.0f;

    auto& pBc = player.AddComponent<scene::BoxCollider2DComponent>();
    pBc.size = {48.0f, 48.0f};

    player.AddComponent<scene::SpriteRendererComponent>(core::Color4::White());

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
    goal.AddComponent<scene::SpriteRendererComponent>(core::Color4{0.2f, 0.6f, 1.0f, 1.0f});

    // Wireframe Debugger
    renderer::Debugger debugger;

    // Physics Callbacks
    int collectibleCount = 0;
    bool gameWon = false;
    core::Vec2 respawnPoint = pt.position;

    physics.SetOnTriggerEnter([&](const physics::CollisionEvent& ev) {
        scene::Entity a = scene.FindEntityByUUID(ev.entityA);
        scene::Entity b = scene.FindEntityByUUID(ev.entityB);
        if (!a.IsValid() || !b.IsValid()) return;

        if (a.GetTag() != "Player" && b.GetTag() != "Player") return;

        scene::Entity other = (a.GetTag() == "Player") ? b : a;

        if (other.GetTag() == "Gem") {
            collectibleCount++;
            audio::AudioEngine::PlayEffect(audio::SoundEffect::Collect);
            core::Logger::Info("Collected Gem! Total score: {}", collectibleCount);
            scene.DestroyEntity(other);
        } else if (other.GetTag() == "Spikes") {
            audio::AudioEngine::PlayEffect(audio::SoundEffect::HazardHit);
            core::Logger::Info("Hit hazard! Respawning player...");
            auto& playerTc = player.GetComponent<scene::TransformComponent>();
            playerTc.position = respawnPoint;
            player.GetComponent<scene::Rigidbody2DComponent>().linearVelocity = {0.0f, 0.0f};
        } else if (other.GetTag() == "Goal" && !gameWon) {
            gameWon = true;
            audio::AudioEngine::PlayEffect(audio::SoundEffect::LevelWin);
            core::Logger::Info("VICTORY! Level completed with {} collectibles!", collectibleCount);
        }
    });

    core::Timer timer;
    core::Logger::Info("Entering main game loop. Controls: A/D/Arrows to move, Space to Jump, F1 for Collider Debug, Esc to Quit.");

    // 7. Main Simulation Loop
    while (window.PollEvents()) {
        float dt = timer.Tick();
        if (dt > 0.05f) dt = 0.05f; // Clamp delta time to avoid large physics steps

        // Input & Controls
        if (window.IsKeyDown(platform::KeyCode::Escape)) {
            core::Logger::Info("Escape pressed, initiating clean shutdown");
            break;
        }

        if (window.IsKeyDown(platform::KeyCode::F1)) {
            debugger.ToggleColliders();
        }

        auto& rb = player.GetComponent<scene::Rigidbody2DComponent>();
        float moveAxis = 0.0f;
        if (window.IsKeyDown(platform::KeyCode::A) || window.IsKeyDown(platform::KeyCode::Left)) moveAxis -= 1.0f;
        if (window.IsKeyDown(platform::KeyCode::D) || window.IsKeyDown(platform::KeyCode::Right)) moveAxis += 1.0f;

        rb.linearVelocity.x = moveAxis * 240.0f;

        // Jump if on ground (checking near ground)
        if (window.IsKeyDown(platform::KeyCode::Space) && std::abs(rb.linearVelocity.y) < 2.0f) {
            rb.linearVelocity.y = 420.0f; // Jump impulse
            audio::AudioEngine::PlayEffect(audio::SoundEffect::Jump);
        }

        // Fixed Physics Step
        physics.Step(scene, dt);
        animPlayer.Update(dt);

        // Viewport and Projection
        uint32_t w = window.GetWidth();
        uint32_t h = window.GetHeight();
        renderer.SetViewport(w, h);

        float halfW = static_cast<float>(w) * 0.5f;
        float halfH = static_cast<float>(h) * 0.5f;
        core::Mat4 projection = core::Mat4::Orthographic(-halfW, halfW, -halfH, halfH, -1.0f, 1.0f);

        // Render Frame
        renderer.Clear(core::Color4::AkiraDark());
        renderer.Begin(projection);

        // 1. Background Grid
        renderer.DrawSprite({0.0f, 0.0f}, {static_cast<float>(w), static_cast<float>(h)}, gridTexture,
                            core::Color4{0.4f, 0.4f, 0.45f, 1.0f});

        // 2. Render Scene Entities (Ground, Platforms, Collectibles, Goal)
        for (auto& entity : scene.GetAllEntities()) {
            if (entity.GetTag() == "Player") continue; // Player rendered with hero texture
            if (!entity.HasComponent<scene::TransformComponent>() ||
                !entity.HasComponent<scene::SpriteRendererComponent>()) continue;

            const auto& tc = entity.GetComponent<scene::TransformComponent>();
            const auto& sc = entity.GetComponent<scene::SpriteRendererComponent>();
            renderer.DrawQuad(tc.position, tc.scale, sc.color);
        }

        // 3. Render Animated Hero Sprite
        const auto& playerTc = player.GetComponent<scene::TransformComponent>();
        renderer.DrawSprite(playerTc.position, playerTc.scale, heroTexture, core::Color4::White());

        // 4. Debug Wireframes
        if (debugger.IsShowingColliders()) {
            std::vector<renderer::DebugBox> debugBoxes;
            for (auto& entity : scene.GetAllEntities()) {
                if (!entity.HasComponent<scene::BoxCollider2DComponent>() ||
                    !entity.HasComponent<scene::TransformComponent>()) continue;
                const auto& etc = entity.GetComponent<scene::TransformComponent>();
                const auto& ebc = entity.GetComponent<scene::BoxCollider2DComponent>();
                debugBoxes.push_back({etc.position + ebc.offset, ebc.size, ebc.isTrigger});
            }
            debugger.RenderBoxes(renderer, debugBoxes);
        }

        renderer.End();
        window.SwapBuffers();

        if (testMode && timer.FrameCount() >= maxTestFrames) {
            core::Logger::Info("Test mode completed {} frames successfully (Avg FPS: {:.1f})",
                               timer.FrameCount(), timer.FramesPerSecond());
            break;
        }
    }

    // 8. Clean Teardown
    core::Logger::Info("Releasing engine resources...");
    heroTexture.Destroy();
    gridTexture.Destroy();
    renderer.Shutdown();
    audio::AudioEngine::Shutdown();
    rhi::DestroyOpenGLContext(window.GetHDC(), glContext);
    window.Close();

    core::Logger::Info("AKIRA Engine shut down cleanly. Result: SUCCESS.");
    return 0;
}
