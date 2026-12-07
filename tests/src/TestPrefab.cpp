#include "akira/scene/Scene.hpp"
#include "akira/scene/Prefab.hpp"
#include "akira/core/Log.hpp"
#include <iostream>
#include <cstdlib>

using namespace akira;

static void Expect(bool condition, const char* msg) {
    if (!condition) {
        core::Logger::Error("Prefab Test Assertion Failed: {}", msg);
        std::exit(1);
    }
}

int main() {
    core::Logger::Info("Running AkiraPrefab Unit Tests...");

    scene::Scene sceneA;
    scene::Entity original = sceneA.CreateEntity("GoldenCoin");
    original.GetComponent<scene::TransformComponent>().position = {50.0f, 75.0f};
    original.GetComponent<scene::TransformComponent>().scale = {16.0f, 16.0f};
    original.AddComponent<scene::SpriteRendererComponent>(core::Color4{1.0f, 0.85f, 0.0f, 1.0f});
    auto& bc = original.AddComponent<scene::BoxCollider2DComponent>(core::Vec2{16.0f, 16.0f});
    bc.offset = {2.0f, -3.0f};
    bc.isTrigger = true;
    auto& sc = original.AddComponent<scene::ScriptComponent>("CoinSpin");
    sc.enabled = false;
    original.AddComponent<scene::AudioSourceComponent>(1, true);
    original.AddComponent<scene::AnimationPlayerComponent>("Spin", 0.15f, true);

    std::filesystem::path prefabFile = "tests_temp_prefabs/Coin.prefab";
    bool saveOk = scene::Prefab::SavePrefab(original, prefabFile);
    Expect(saveOk, "Saving prefab should succeed");
    Expect(std::filesystem::exists(prefabFile), "Prefab file should exist on disk");

    // Instantiate into a completely different scene
    scene::Scene sceneB;
    scene::Entity clone = scene::Prefab::Instantiate(sceneB, prefabFile);
    Expect(clone.IsValid(), "Instantiated clone entity should be valid");
    Expect(clone.GetTag() == "GoldenCoin", "Tag should match prefab");
    Expect(clone.GetUUID() != original.GetUUID(), "Clone must receive its own distinct UUID");
    Expect(clone.HasComponent<scene::SpriteRendererComponent>(), "Clone should have SpriteRendererComponent");
    Expect(clone.HasComponent<scene::BoxCollider2DComponent>(), "Clone should have BoxCollider2DComponent");
    Expect(clone.HasComponent<scene::ScriptComponent>(), "Clone should have ScriptComponent");

    const auto& cBc = clone.GetComponent<scene::BoxCollider2DComponent>();
    Expect(cBc.offset.x == 2.0f && cBc.offset.y == -3.0f, "Clone BoxCollider2D offset should match");
    const auto& cSc = clone.GetComponent<scene::ScriptComponent>();
    Expect(cSc.className == "CoinSpin" && !cSc.enabled, "Clone script enabled flag should match");
    Expect(clone.HasComponent<scene::AudioSourceComponent>(), "Clone should have AudioSourceComponent");
    Expect(clone.GetComponent<scene::AudioSourceComponent>().soundEffect == 1, "Clone AudioSource effect should match");
    Expect(clone.HasComponent<scene::AnimationPlayerComponent>(), "Clone should have AnimationPlayerComponent");
    Expect(clone.GetComponent<scene::AnimationPlayerComponent>().defaultClip == "Spin", "Clone AnimationPlayer clip should match");

    const auto& cTc = clone.GetComponent<scene::TransformComponent>();
    Expect(cTc.position.x == 50.0f && cTc.position.y == 75.0f, "Clone position should match");
    Expect(cTc.scale.x == 16.0f && cTc.scale.y == 16.0f, "Clone scale should match");

    // Clean up
    std::filesystem::remove_all("tests_temp_prefabs");

    core::Logger::Info("All AkiraPrefab unit tests PASSED.");
    return 0;
}

