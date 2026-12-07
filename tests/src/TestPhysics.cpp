#include "akira/scene/Scene.hpp"
#include "akira/physics/PhysicsEngine2D.hpp"
#include "akira/core/Log.hpp"
#include <iostream>
#include <cstdlib>

using namespace akira;

static void Expect(bool condition, const char* msg) {
    if (!condition) {
        core::Logger::Error("Physics Test Assertion Failed: {}", msg);
        std::exit(1);
    }
}

int main() {
    core::Logger::Info("Running AkiraPhysics Unit Tests...");

    scene::Scene scene;
    physics::PhysicsEngine2D physics;
    physics.SetGravity({0.0f, -100.0f}); // Small gravity for testing

    // Static Ground at y = 0
    scene::Entity ground = scene.CreateEntity("Ground");
    ground.GetComponent<scene::TransformComponent>().position = {0.0f, 0.0f};
    auto& gRb = ground.AddComponent<scene::Rigidbody2DComponent>(scene::RigidbodyType::Static);
    (void)gRb;
    auto& gBc = ground.AddComponent<scene::BoxCollider2DComponent>(core::Vec2{200.0f, 20.0f});
    (void)gBc;

    // Dynamic Box at y = 50 (falling towards ground)
    scene::Entity box = scene.CreateEntity("FallingBox");
    box.GetComponent<scene::TransformComponent>().position = {0.0f, 50.0f};
    auto& bRb = box.AddComponent<scene::Rigidbody2DComponent>(scene::RigidbodyType::Dynamic);
    bRb.gravityScale = 1.0f;
    auto& bBc = box.AddComponent<scene::BoxCollider2DComponent>(core::Vec2{20.0f, 20.0f});
    (void)bBc;

    bool collisionFired = false;
    physics.SetOnCollisionEnter([&](const physics::CollisionEvent& ev) {
        collisionFired = true;
    });

    // Step physics for 1.0 second (60 steps of 1/60s)
    constexpr float dt = 1.0f / 60.0f;
    for (int i = 0; i < 60; ++i) {
        physics.Step(scene, dt);
    }

    // Verify box fell and collided with ground
    const auto& boxPos = box.GetComponent<scene::TransformComponent>().position;
    Expect(boxPos.y < 50.0f, "Box should have fallen under gravity");
    Expect(collisionFired, "Collision callback should have fired upon landing on ground");
    // Half box (10) + half ground (10) = resting at approx y = 20
    Expect(boxPos.y >= 15.0f, "Box should not fall through ground collider");

    core::Logger::Info("Box settled at y = {:.2f} after collision", boxPos.y);
    core::Logger::Info("All AkiraPhysics unit tests PASSED.");
    return 0;
}

