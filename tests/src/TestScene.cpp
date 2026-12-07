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
    pt.scale = {32.0f, 32.0f};

    player.AddComponent<SpriteRendererComponent>(core::Color4::Green(), "textures/hero.png", 1);
    player.AddComponent<Rigidbody2DComponent>(RigidbodyType::Dynamic);
    player.AddComponent<BoxCollider2DComponent>(core::Vec2{32.0f, 32.0f});

    Entity ground = scene->CreateEntity("GroundPlatform");
    ground.GetComponent<TransformComponent>().position = {0.0f, -100.0f};
    ground.AddComponent<Rigidbody2DComponent>(RigidbodyType::Static);

    Expect(scene->GetEntityCount() == 2, "Scene should contain 2 entities");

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
    Expect(loadedScene->GetEntityCount() == 2, "Loaded scene should contain 2 entities");

    Entity loadedPlayer = loadedScene->FindEntityByTag("HeroPlayer");
    Expect(loadedPlayer.IsValid(), "Loaded player entity must exist");
    Expect(loadedPlayer.HasComponent<SpriteRendererComponent>(), "Loaded player must have SpriteRendererComponent");
    Expect(loadedPlayer.HasComponent<Rigidbody2DComponent>(), "Loaded player must have Rigidbody2DComponent");
    Expect(loadedPlayer.HasComponent<BoxCollider2DComponent>(), "Loaded player must have BoxCollider2DComponent");

    const auto& loadedPt = loadedPlayer.GetComponent<TransformComponent>();
    Expect(std::abs(loadedPt.position.x - 128.0f) < 0.001f, "Loaded X position mismatch");
    Expect(std::abs(loadedPt.position.y - 256.0f) < 0.001f, "Loaded Y position mismatch");

    core::Logger::Info("All AkiraScene & Serialization unit tests PASSED.");
    return 0;
}

