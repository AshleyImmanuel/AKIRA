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

    int collisionEnterCount = 0;
    int collisionExitCount = 0;
    physics.SetOnCollisionEnter([&](const physics::CollisionEvent&) {
        ++collisionEnterCount;
    });
    physics.SetOnCollisionExit([&](const physics::CollisionEvent&) {
        ++collisionExitCount;
    });

    // Step physics for 1.0 second (60 steps of 1/60s)
    constexpr float dt = 1.0f / 60.0f;
    for (int i = 0; i < 60; ++i) {
        physics.Step(scene, dt);
    }

    // Verify box fell, collided once on entry, settled, and had vertical velocity resolved
    const auto& boxPos = box.GetComponent<scene::TransformComponent>().position;
    const auto& boxVel = box.GetComponent<scene::Rigidbody2DComponent>().linearVelocity;
    Expect(boxPos.y < 50.0f, "Box should have fallen under gravity");
    Expect(collisionEnterCount == 1, "OnCollisionEnter should fire once upon landing");
    Expect(boxPos.y >= 15.0f, "Box should not fall through ground collider");
    Expect(std::abs(boxVel.y) < 5.0f, "Vertical velocity should be resolved upon landing");

    // Verify friction slows horizontal sliding on ground
    box.GetComponent<scene::Rigidbody2DComponent>().linearVelocity.x = 120.0f;
    for (int i = 0; i < 30; ++i) {
        physics.Step(scene, dt);
    }
    Expect(box.GetComponent<scene::Rigidbody2DComponent>().linearVelocity.x < 120.0f,
           "Tangential friction should decelerate sliding body");

    // Verify trigger Enter and Exit
    scene::Entity sensor = scene.CreateEntity("TriggerZone");
    sensor.GetComponent<scene::TransformComponent>().position = {200.0f, 0.0f};
    auto& sBc = sensor.AddComponent<scene::BoxCollider2DComponent>(core::Vec2{40.0f, 40.0f}, true);
    (void)sBc;

    scene::Entity probe = scene.CreateEntity("Probe");
    probe.GetComponent<scene::TransformComponent>().position = {200.0f, 0.0f};
    auto& pRb = probe.AddComponent<scene::Rigidbody2DComponent>(scene::RigidbodyType::Kinematic);
    pRb.gravityScale = 0.0f;
    probe.AddComponent<scene::BoxCollider2DComponent>(core::Vec2{16.0f, 16.0f});

    int triggerEnters = 0;
    int triggerExits = 0;
    physics.SetOnTriggerEnter([&](const physics::CollisionEvent&) { ++triggerEnters; });
    physics.SetOnTriggerExit([&](const physics::CollisionEvent&) { ++triggerExits; });

    physics.Step(scene, dt);
    physics.Step(scene, dt);
    Expect(triggerEnters == 1, "OnTriggerEnter should fire once while staying overlapped");

    probe.GetComponent<scene::TransformComponent>().position = {400.0f, 0.0f};
    physics.Step(scene, dt);
    Expect(triggerExits == 1, "OnTriggerExit should fire once when probe leaves trigger");

    core::Logger::Info("Box settled at y = {:.2f} after collision", boxPos.y);
    core::Logger::Info("All AkiraPhysics unit tests PASSED.");
    return 0;
}

