#include "akira/core/Log.hpp"
#include "akira/core/Math.hpp"
#include "akira/core/Time.hpp"
#include "akira/core/AssetManager.hpp"
#include "akira/core/json.hpp"
#include "akira/platform/Window.hpp"
#include "akira/rhi/OpenGL.hpp"
#include "akira/rhi/Texture.hpp"
#include "akira/renderer/SpriteRenderer.hpp"
#include "akira/renderer/Animation.hpp"
#include "akira/renderer/Debugger.hpp"
#include "akira/scene/Scene.hpp"
#include "akira/scene/SceneSerializer.hpp"
#include "akira/physics/PhysicsEngine2D.hpp"
#include "akira/audio/AudioEngine.hpp"
#include "akira/scripting/ScriptEngine.hpp"

#include <algorithm>
#include <utility>
#include <iostream>
#include <fstream>
#include <filesystem>
#include <string_view>
#include <unordered_map>
#include <charconv>
#include <cctype>
#include <cmath>
#include <cstring>

using namespace akira;
using json = nlohmann::ordered_json;

namespace {

class DefaultPlayerController : public scripting::ScriptInstance {
public:
    void OnUpdate(float /*deltaTime*/) override {
        scene::Entity player = GetEntity();
        if (!player.IsValid() || !player.HasComponent<scene::Rigidbody2DComponent>()) return;

        uint64_t id = static_cast<uint64_t>(player.GetUUID());
        float vx = 0.0f;
        float vy = 0.0f;
        scripting::Akira_Entity_GetVelocity(id, &vx, &vy);

        float moveAxis = 0.0f;
        if (scripting::Akira_Input_IsKeyDown(static_cast<int>(platform::KeyCode::A)) ||
            scripting::Akira_Input_IsKeyDown(static_cast<int>(platform::KeyCode::Left))) {
            moveAxis -= 1.0f;
        }
        if (scripting::Akira_Input_IsKeyDown(static_cast<int>(platform::KeyCode::D)) ||
            scripting::Akira_Input_IsKeyDown(static_cast<int>(platform::KeyCode::Right))) {
            moveAxis += 1.0f;
        }

        vx = moveAxis * 240.0f;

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

void BuildDefaultFirstStepsScene(scene::Scene& scene) {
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
    goal.AddComponent<scene::SpriteRendererComponent>(core::Color4{0.2f, 0.6f, 1.0f, 1.0f});
}

struct RuntimeConfig {
    std::string title{"AKIRA Engine — First Steps [Functional Alpha]"};
    uint32_t width{960};
    uint32_t height{540};
    bool vsync{true};
    std::filesystem::path startScenePath;
};

RuntimeConfig LoadRuntimeConfig(const char* argv0) {
    RuntimeConfig cfg;

    std::filesystem::path exeDir;
    if (argv0) {
        std::error_code ec;
        auto p = std::filesystem::weakly_canonical(argv0, ec);
        if (!ec) exeDir = p.parent_path();
    }

    std::filesystem::path configPath;
    if (std::filesystem::exists("game_config.json")) {
        configPath = "game_config.json";
    } else if (!exeDir.empty() && std::filesystem::exists(exeDir / "game_config.json")) {
        configPath = exeDir / "game_config.json";
    }

    if (!configPath.empty()) {
        std::ifstream f(configPath);
        if (f.is_open()) {
            try {
                json root = json::parse(f);
                cfg.title = root.value("title", cfg.title);
                if (root.contains("window")) {
                    const auto& w = root["window"];
                    cfg.width = w.value("width", cfg.width);
                    cfg.height = w.value("height", cfg.height);
                    cfg.vsync = w.value("vsync", cfg.vsync);
                }
                std::string relScene = root.value("start_scene", "");
                if (!relScene.empty()) {
                    cfg.startScenePath = configPath.parent_path().empty()
                                             ? std::filesystem::path(relScene)
                                             : configPath.parent_path() / relScene;
                }
                core::Logger::Info("Loaded runtime config from {}", configPath.string());
                return cfg;
            } catch (const std::exception& e) {
                core::Logger::Warn("Failed to parse game_config.json: {}", e.what());
            }
        }
    }

    core::AssetManager::EnsureProjectRootWorkingDir();
    std::filesystem::path projectScene = "projects/FirstSteps/Scenes/FirstSteps.scene";
    if (std::filesystem::exists(projectScene)) {
        cfg.startScenePath = projectScene;
    }
    return cfg;
}

uint16_t GlyphBits3x5(char ch) {
    char u = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
    switch (u) {
        case '0': return 0b111'101'101'101'111;
        case '1': return 0b010'110'010'010'111;
        case '2': return 0b111'001'111'100'111;
        case '3': return 0b111'001'111'001'111;
        case '4': return 0b101'101'111'001'001;
        case '5': return 0b111'100'111'001'111;
        case '6': return 0b111'100'111'101'111;
        case '7': return 0b111'001'001'001'001;
        case '8': return 0b111'101'111'101'111;
        case '9': return 0b111'101'111'001'111;
        case 'A': return 0b010'101'111'101'101;
        case 'B': return 0b110'101'110'101'110;
        case 'C': return 0b111'100'100'100'111;
        case 'D': return 0b110'101'101'101'110;
        case 'E': return 0b111'100'110'100'111;
        case 'F': return 0b111'100'110'100'100;
        case 'G': return 0b111'100'101'101'111;
        case 'H': return 0b101'101'111'101'101;
        case 'I': return 0b111'010'010'010'111;
        case 'J': return 0b001'001'001'101'111;
        case 'K': return 0b101'101'110'101'101;
        case 'L': return 0b100'100'100'100'111;
        case 'M': return 0b101'111'101'101'101;
        case 'N': return 0b111'101'101'101'101;
        case 'O': return 0b111'101'101'101'111;
        case 'P': return 0b111'101'111'100'100;
        case 'Q': return 0b111'101'101'111'001;
        case 'R': return 0b110'101'110'101'101;
        case 'S': return 0b111'100'111'001'111;
        case 'T': return 0b111'010'010'010'010;
        case 'U': return 0b101'101'101'101'111;
        case 'V': return 0b101'101'101'101'010;
        case 'W': return 0b101'101'101'111'101;
        case 'X': return 0b101'101'010'101'101;
        case 'Y': return 0b101'101'010'010'010;
        case 'Z': return 0b111'001'010'100'111;
        case ':': return 0b000'010'000'010'000;
        case '!': return 0b010'010'010'000'010;
        case '-': return 0b000'000'111'000'000;
        default:  return 0;
    }
}

void DrawHudText(renderer::SpriteRenderer& renderer, const std::string& text,
                 float startX, float startY, float pixelSize, const core::Color4& color) {
    float cursorX = startX;
    for (char ch : text) {
        if (ch == ' ') {
            cursorX += pixelSize * 4.0f;
            continue;
        }
        uint16_t bits = GlyphBits3x5(ch);
        for (int row = 0; row < 5; ++row) {
            for (int col = 0; col < 3; ++col) {
                int bitIdx = (4 - row) * 3 + (2 - col);
                if (bits & (1u << bitIdx)) {
                    float px = cursorX + (col + 0.5f) * pixelSize;
                    float py = startY - (row + 0.5f) * pixelSize;
                    renderer.DrawQuad({px, py}, {pixelSize, pixelSize}, color);
                }
            }
        }
        cursorX += pixelSize * 4.0f;
    }
}

} // namespace

int main(int argc, char* argv[]) {
    RuntimeConfig rtConfig = LoadRuntimeConfig(argc > 0 ? argv[0] : nullptr);

    core::Logger::Info("=================================================");
    core::Logger::Info("AKIRA Engine — Standalone Game Runtime");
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
            std::from_chars(argv[i + 1], argv[i + 1] + std::strlen(argv[i + 1]), maxTestFrames);
            i++;
            core::Logger::Info("Benchmark frame limit set to: {}", maxTestFrames);
        } else if (arg == "--help") {
            std::cout << "AKIRA Engine Standalone Runtime\n"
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
    config.title = rtConfig.title;
    config.width = rtConfig.width;
    config.height = rtConfig.height;
    config.vsync = rtConfig.vsync;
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

    renderer::AnimationClip runClip("Run", true);
    runClip.AddFrame({{0.0f, 0.0f}, {1.0f, 1.0f}, 0.12f, ""});
    runClip.AddFrame({{0.0f, 0.0f}, {1.0f, 1.0f}, 0.12f, ""});
    animPlayer.AddClip(runClip);

    animPlayer.Play("Idle");
    bool facingLeft = false;

    // 6. Load Scene from game_config / project or build default level
    scene::Scene scene;
    auto loadLevelIntoScene = [&](scene::Scene& targetScene) {
        targetScene = scene::Scene();
        if (!rtConfig.startScenePath.empty() && std::filesystem::exists(rtConfig.startScenePath)) {
            scene::SceneSerializer serializer(&targetScene);
            if (serializer.Deserialize(rtConfig.startScenePath.string())) {
                core::Logger::Info("Loaded scene: {}", rtConfig.startScenePath.string());
            }
        }
        if (targetScene.GetEntityCount() == 0) {
            BuildDefaultFirstStepsScene(targetScene);
            core::Logger::Info("Populated default First Steps platformer scene");
        }
        scene::Entity p = targetScene.FindEntityByTag("Player");
        if (p.IsValid() && !p.HasComponent<scene::ScriptComponent>()) {
            p.AddComponent<scene::ScriptComponent>("PlayerController");
        }
    };

    loadLevelIntoScene(scene);

    auto triggerSceneStartAudio = [&]() {
        for (auto& ent : scene.GetAllEntities()) {
            if (ent.HasComponent<scene::AudioSourceComponent>()) {
                const auto& ac = ent.GetComponent<scene::AudioSourceComponent>();
                if (ac.playOnStart && ac.soundEffect >= 0 && ac.soundEffect <= 3) {
                    audio::AudioEngine::PlayEffect(static_cast<audio::SoundEffect>(ac.soundEffect));
                }
            }
        }
    };
    triggerSceneStartAudio();

    std::unordered_map<std::string, rhi::Texture2D> runtimeTextures;
    std::filesystem::path assetSearchRoot = rtConfig.startScenePath.empty()
        ? std::filesystem::current_path()
        : rtConfig.startScenePath.parent_path().parent_path();
    auto resolveRuntimeTexture = [&](const std::string& textureAssetId) -> const rhi::Texture2D* {
        if (textureAssetId.empty()) return nullptr;
        auto it = runtimeTextures.find(textureAssetId);
        if (it != runtimeTextures.end()) {
            return it->second.IsValid() ? &it->second : nullptr;
        }
        std::filesystem::path candidate = assetSearchRoot / textureAssetId;
        if (!std::filesystem::exists(candidate)) candidate = assetSearchRoot / "Assets" / textureAssetId;
        if (!std::filesystem::exists(candidate)) candidate = std::filesystem::path(textureAssetId);
        if (!std::filesystem::exists(candidate)) return nullptr;

        rhi::Texture2D tex;
        if (!tex.LoadFromBmpFile(candidate, rhi::TextureFilter::Nearest)) return nullptr;
        auto [inserted, _] = runtimeTextures.emplace(textureAssetId, std::move(tex));
        return &inserted->second;
    };

    scene::Entity player = scene.FindEntityByTag("Player");

    scripting::ScriptEngine::Initialize(&scene, &window);
    scripting::ScriptEngine::RegisterScriptClass("PlayerController", []() {
        return std::make_unique<DefaultPlayerController>();
    });
    scripting::ScriptEngine::OnSceneStart(scene);

    physics::PhysicsEngine2D physics;
    physics.SetGravity({0.0f, -980.0f});

    // Wireframe Debugger
    renderer::Debugger debugger;
    bool prevF1Down = false;
    bool prevRDown = false;

    // Physics Callbacks
    int collectibleCount = 0;
    bool gameWon = false;
    core::Vec2 respawnPoint{0.0f, -40.0f};
    if (player.IsValid() && player.HasComponent<scene::TransformComponent>()) {
        respawnPoint = player.GetComponent<scene::TransformComponent>().position;
    }

    physics.SetOnTriggerEnter([&](const physics::CollisionEvent& ev) {
        scene::Entity a = scene.FindEntityByUUID(ev.entityA);
        scene::Entity b = scene.FindEntityByUUID(ev.entityB);
        if (!a.IsValid() || !b.IsValid()) return;

        if (a.GetTag() != "Player" && b.GetTag() != "Player") return;

        scene::Entity activePlayer = (a.GetTag() == "Player") ? a : b;
        scene::Entity other = (a.GetTag() == "Player") ? b : a;
        const std::string& otherTag = other.GetTag();

        if (otherTag == "Gem" || otherTag == "CollectibleGem") {
            collectibleCount++;
            audio::AudioEngine::PlayEffect(audio::SoundEffect::Collect);
            core::Logger::Info("Collected Gem! Total score: {}", collectibleCount);
            scene.DestroyEntity(other);
        } else if (otherTag == "Spikes" || otherTag == "HazardSpikes") {
            audio::AudioEngine::PlayEffect(audio::SoundEffect::HazardHit);
            core::Logger::Info("Hit hazard! Respawning player...");
            activePlayer.GetComponent<scene::TransformComponent>().position = respawnPoint;
            if (activePlayer.HasComponent<scene::Rigidbody2DComponent>()) {
                activePlayer.GetComponent<scene::Rigidbody2DComponent>().linearVelocity = {0.0f, 0.0f};
            }
        } else if ((otherTag == "Goal" || otherTag == "GoalExit") && !gameWon) {
            gameWon = true;
            audio::AudioEngine::PlayEffect(audio::SoundEffect::LevelWin);
            core::Logger::Info("VICTORY! Level completed with {} collectibles!", collectibleCount);
        }
    });

    core::Timer timer;
    core::Logger::Info("Entering main game loop. Controls: A/D/Arrows to move, Space to Jump, R to Restart, F1 for Collider Debug, Esc to Quit.");

    // 7. Main Simulation Loop
    while (window.PollEvents()) {
        float dt = timer.Tick();
        if (dt > 0.05f) dt = 0.05f;

        if (window.IsKeyDown(platform::KeyCode::Escape)) {
            core::Logger::Info("Escape pressed, initiating clean shutdown");
            break;
        }

        bool f1Down = window.IsKeyDown(platform::KeyCode::F1);
        if (f1Down && !prevF1Down) {
            debugger.ToggleColliders();
        }
        prevF1Down = f1Down;

        bool rDown = window.IsKeyDown(platform::KeyCode::R);
        if (rDown && !prevRDown) {
            scripting::ScriptEngine::OnSceneStop(scene);
            physics.ResetState();
            loadLevelIntoScene(scene);

    auto triggerSceneStartAudio = [&]() {
        for (auto& ent : scene.GetAllEntities()) {
            if (ent.HasComponent<scene::AudioSourceComponent>()) {
                const auto& ac = ent.GetComponent<scene::AudioSourceComponent>();
                if (ac.playOnStart && ac.soundEffect >= 0 && ac.soundEffect <= 3) {
                    audio::AudioEngine::PlayEffect(static_cast<audio::SoundEffect>(ac.soundEffect));
                }
            }
        }
    };
    triggerSceneStartAudio();
            collectibleCount = 0;
            gameWon = false;
            player = scene.FindEntityByTag("Player");
            facingLeft = false;
            animPlayer.Play("Idle");
            if (player.IsValid() && player.HasComponent<scene::TransformComponent>()) {
                respawnPoint = player.GetComponent<scene::TransformComponent>().position;
            }
            scripting::ScriptEngine::OnSceneStart(scene);
            triggerSceneStartAudio();
            core::Logger::Info("Level restarted");
        }
        prevRDown = rDown;

        // Script update, Physics step, Animation update
        scripting::ScriptEngine::OnSceneUpdate(scene, dt);
        physics.Step(scene, dt);
        if (player.IsValid() && player.HasComponent<scene::Rigidbody2DComponent>()) {
            float vx = player.GetComponent<scene::Rigidbody2DComponent>().linearVelocity.x;
            if (vx < -5.0f) {
                facingLeft = true;
            } else if (vx > 5.0f) {
                facingLeft = false;
            }
            animPlayer.Play(std::abs(vx) > 5.0f ? "Run" : "Idle");
        }
        animPlayer.Update(dt);

        // Viewport and Camera Projection
        uint32_t w = window.GetWidth();
        uint32_t h = window.GetHeight();
        renderer.SetViewport(w, h);

        core::Vec2 camPos{0.0f, 0.0f};
        float camZoom = 1.0f;
        core::Color4 clearCol = core::Color4::AkiraDark();

        for (auto& entity : scene.GetAllEntities()) {
            if (entity.HasComponent<scene::Camera2DComponent>()) {
                const auto& cc = entity.GetComponent<scene::Camera2DComponent>();
                if (cc.isPrimary) {
                    camPos = entity.GetComponent<scene::TransformComponent>().position;
                    camZoom = std::max(0.1f, cc.zoom);
                    clearCol = cc.clearColor;
                    break;
                }
            }
        }

        float halfW = (static_cast<float>(w) * 0.5f) / camZoom;
        float halfH = (static_cast<float>(h) * 0.5f) / camZoom;
        core::Mat4 projection = core::Mat4::Orthographic(
            -halfW + camPos.x, halfW + camPos.x,
            -halfH + camPos.y, halfH + camPos.y,
            -1.0f, 1.0f
        );

        // Render Frame
        renderer.ResetStats();
        renderer.Clear(clearCol);
        renderer.Begin(projection);

        // 1. Background Grid
        renderer.DrawSprite(camPos, {halfW * 2.0f, halfH * 2.0f}, gridTexture,
                            core::Color4{0.4f, 0.4f, 0.45f, 1.0f});

        // 2. Render Scene Entities (sorted by SpriteRendererComponent::sortingLayer)
        struct RuntimeDrawItem {
            scene::Entity entity;
            int sortingLayer{0};
        };
        std::vector<RuntimeDrawItem> drawQueue;
        auto allEntities = scene.GetAllEntities();
        drawQueue.reserve(allEntities.size());
        for (auto& entity : allEntities) {
            if (!entity.HasComponent<scene::TransformComponent>()) continue;
            int layer = entity.HasComponent<scene::SpriteRendererComponent>()
                            ? entity.GetComponent<scene::SpriteRendererComponent>().sortingLayer
                            : 0;
            drawQueue.push_back({entity, layer});
        }
        std::stable_sort(drawQueue.begin(), drawQueue.end(), [](const RuntimeDrawItem& a, const RuntimeDrawItem& b) {
            return a.sortingLayer < b.sortingLayer;
        });

        for (auto& item : drawQueue) {
            scene::Entity& entity = item.entity;
            const auto& tc = entity.GetComponent<scene::TransformComponent>();

            if (entity.GetTag() == "Player") {
                const rhi::Texture2D* tex = &heroTexture;
                core::Color4 tint = core::Color4::White();
                if (entity.HasComponent<scene::SpriteRendererComponent>()) {
                    const auto& sc = entity.GetComponent<scene::SpriteRendererComponent>();
                    tint = sc.color;
                    if (const rhi::Texture2D* customTex = resolveRuntimeTexture(sc.textureAssetId)) {
                        tex = customTex;
                    }
                }
                core::Vec2 uvMin{0.0f, 0.0f};
                core::Vec2 uvMax{1.0f, 1.0f};
                if (const renderer::AnimationFrame* frame = animPlayer.GetCurrentFrame()) {
                    uvMin = frame->uvMin;
                    uvMax = frame->uvMax;
                }
                if (facingLeft) {
                    std::swap(uvMin.x, uvMax.x);
                }
                renderer.DrawSpriteRegion(tc.position, tc.scale, uvMin, uvMax, *tex, tint, tc.rotation);
                continue;
            }

            if (!entity.HasComponent<scene::SpriteRendererComponent>()) continue;
            const auto& sc = entity.GetComponent<scene::SpriteRendererComponent>();
            if (const rhi::Texture2D* tex = resolveRuntimeTexture(sc.textureAssetId)) {
                renderer.DrawSprite(tc.position, tc.scale, *tex, sc.color, tc.rotation);
            } else {
                renderer.DrawQuad(tc.position, tc.scale, sc.color, tc.rotation);
            }
        }

        // 3. Debug Wireframes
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

        // 4. Lightweight Screen-Space HUD Overlay
        core::Mat4 hudProj = core::Mat4::Orthographic(0.0f, static_cast<float>(w), 0.0f, static_cast<float>(h), -1.0f, 1.0f);
        renderer.Begin(hudProj);
        float hudTop = static_cast<float>(h) - 16.0f;
        renderer.DrawQuad({112.0f, hudTop - 10.0f}, {204.0f, 28.0f}, core::Color4{0.05f, 0.06f, 0.09f, 0.78f});
        DrawHudText(renderer, "GEMS: " + std::to_string(collectibleCount), 22.0f, hudTop, 3.0f, core::Color4{1.0f, 0.85f, 0.15f, 1.0f});
        DrawHudText(renderer, "R: RESET", 122.0f, hudTop, 3.0f, core::Color4{0.75f, 0.82f, 0.90f, 1.0f});

        if (gameWon) {
            float cx = static_cast<float>(w) * 0.5f;
            float cy = static_cast<float>(h) * 0.65f;
            renderer.DrawQuad({cx, cy}, {440.0f, 64.0f}, core::Color4{0.06f, 0.12f, 0.20f, 0.90f});
            DrawHudText(renderer, "YOU WIN! PRESS R TO RESTART", cx - 196.0f, cy + 10.0f, 3.5f, core::Color4{0.40f, 0.92f, 0.55f, 1.0f});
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
    scripting::ScriptEngine::OnSceneStop(scene);
    scripting::ScriptEngine::Shutdown();
    runtimeTextures.clear();
    heroTexture.Destroy();
    gridTexture.Destroy();
    renderer.Shutdown();
    audio::AudioEngine::Shutdown();
    rhi::DestroyOpenGLContext(window.GetHDC(), glContext);
    window.Close();

    core::Logger::Info("AKIRA Engine shut down cleanly. Result: SUCCESS.");
    return 0;
}
