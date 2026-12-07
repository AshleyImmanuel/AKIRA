#include "akira/scene/Scene.hpp"
#include "akira/scene/SceneSerializer.hpp"
#include "akira/core/Log.hpp"
#include <iostream>
#include <cstdlib>

using namespace akira;
using namespace akira::scene;

static void Expect(bool condition, const char* msg) {
    if (!condition) {
        core::Logger::Error("Scene Test Assertion Failed: {}", msg);
        std::exit(1);
    }
}

int main() {
    core::Logger::Info("Running AkiraScene & Serialization Unit Tests...");

    // 1. Create scene and entities
    auto scene = std::make_shared<Scene>();
    Entity player = scene->CreateEntity("HeroPlayer");
    Expect(player.IsValid(), "Entity must be valid");
    Expect(player.GetTag() == "HeroPlayer", "Entity tag mismatch");

    auto& pt = player.GetComponent<TransformComponent>();
    pt.position = {128.0f, 256.0f};
    pt.rotation = 45.0f;
    pt.scale = {32.0f, 32.0f};

    player.AddComponent<SpriteRendererComponent>(core::Color4::Green(), "textures/hero.png", 1);
    player.AddComponent<Rigidbody2DComponent>(RigidbodyType::Dynamic);
    auto& pbc = player.AddComponent<BoxCollider2DComponent>(core::Vec2{32.0f, 32.0f});
    pbc.offset = {4.0f, -2.0f};
    auto& psc = player.AddComponent<ScriptComponent>("PlayerController");
    psc.enabled = false;
    auto& pas = player.AddComponent<AudioSourceComponent>(1, true);
    pas.volume = 0.75f;
    auto& pap = player.AddComponent<AnimationPlayerComponent>("Run", 0.12f, true);
    pap.playing = false;

    Entity ground = scene->CreateEntity("GroundPlatform");
    ground.GetComponent<TransformComponent>().position = {0.0f, -100.0f};
    ground.AddComponent<Rigidbody2DComponent>(RigidbodyType::Static);

    Entity cam = scene->CreateEntity("MainCamera");
    auto& camComp = cam.AddComponent<Camera2DComponent>(1.5f, true);
    camComp.clearColor = {0.15f, 0.25f, 0.35f, 1.0f};

    Expect(scene->GetEntityCount() == 3, "Scene should contain 3 entities");

    // 2. Serialize to JSON string
    SceneSerializer serializer(scene);
    std::string jsonStr = serializer.SerializeToString();
    Expect(!jsonStr.empty(), "Serialized JSON string must not be empty");
    Expect(jsonStr.find("HeroPlayer") != std::string::npos, "JSON should contain HeroPlayer");
    Expect(jsonStr.find("GroundPlatform") != std::string::npos, "JSON should contain GroundPlatform");

    // 3. Deserialize into fresh scene
    auto loadedScene = std::make_shared<Scene>();
    SceneSerializer deserializer(loadedScene);
    bool ok = deserializer.DeserializeFromString(jsonStr);
    Expect(ok, "Deserialization should succeed");
    Expect(loadedScene->GetEntityCount() == 3, "Loaded scene should contain 3 entities");

    Entity loadedPlayer = loadedScene->FindEntityByTag("HeroPlayer");
    Expect(loadedPlayer.IsValid(), "Loaded player entity must exist");
    Expect(loadedPlayer.HasComponent<SpriteRendererComponent>(), "Loaded player must have SpriteRendererComponent");
    Expect(loadedPlayer.HasComponent<Rigidbody2DComponent>(), "Loaded player must have Rigidbody2DComponent");
    Expect(loadedPlayer.HasComponent<BoxCollider2DComponent>(), "Loaded player must have BoxCollider2DComponent");
    Expect(loadedPlayer.HasComponent<ScriptComponent>(), "Loaded player must have ScriptComponent");

    const auto& loadedPt = loadedPlayer.GetComponent<TransformComponent>();
    Expect(std::abs(loadedPt.position.x - 128.0f) < 0.001f, "Loaded X position mismatch");
    Expect(std::abs(loadedPt.position.y - 256.0f) < 0.001f, "Loaded Y position mismatch");
    Expect(std::abs(loadedPt.rotation - 45.0f) < 0.001f, "Loaded rotation mismatch");

    const auto& loadedBc = loadedPlayer.GetComponent<BoxCollider2DComponent>();
    Expect(std::abs(loadedBc.offset.x - 4.0f) < 0.001f && std::abs(loadedBc.offset.y + 2.0f) < 0.001f,
           "Loaded BoxCollider2D offset mismatch");

    const auto& loadedSc = loadedPlayer.GetComponent<ScriptComponent>();
    Expect(loadedSc.className == "PlayerController" && !loadedSc.enabled,
           "Loaded Script enabled flag mismatch");

    Expect(loadedPlayer.HasComponent<AudioSourceComponent>(), "Loaded player must have AudioSourceComponent");
    const auto& loadedAs = loadedPlayer.GetComponent<AudioSourceComponent>();
    Expect(loadedAs.soundEffect == 1 && loadedAs.playOnStart && std::abs(loadedAs.volume - 0.75f) < 0.001f,
           "Loaded AudioSourceComponent mismatch");

    Expect(loadedPlayer.HasComponent<AnimationPlayerComponent>(), "Loaded player must have AnimationPlayerComponent");
    const auto& loadedAp = loadedPlayer.GetComponent<AnimationPlayerComponent>();
    Expect(loadedAp.defaultClip == "Run" && std::abs(loadedAp.frameDuration - 0.12f) < 0.001f && !loadedAp.playing,
           "Loaded AnimationPlayerComponent mismatch");

    Entity loadedCam = loadedScene->FindEntityByTag("MainCamera");
    Expect(loadedCam.IsValid() && loadedCam.HasComponent<Camera2DComponent>(), "Loaded camera must exist");
    const auto& loadedCamComp = loadedCam.GetComponent<Camera2DComponent>();
    Expect(std::abs(loadedCamComp.clearColor.r - 0.15f) < 0.001f &&
           std::abs(loadedCamComp.clearColor.g - 0.25f) < 0.001f &&
           std::abs(loadedCamComp.clearColor.b - 0.35f) < 0.001f,
           "Loaded Camera2D clearColor mismatch");

    core::Logger::Info("All AkiraScene & Serialization unit tests PASSED.");
    return 0;
}

