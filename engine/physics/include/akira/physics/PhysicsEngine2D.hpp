#pragma once

#include "akira/core/Math.hpp"
#include "akira/core/UUID.hpp"
#include "akira/scene/Scene.hpp"
#include <vector>
#include <functional>
#include <set>
#include <utility>

namespace akira::physics {

struct CollisionEvent {
    core::UUID entityA;
    core::UUID entityB;
    bool isTrigger{false};
    core::Vec2 normal{0.0f, 0.0f};
    float penetration{0.0f};
};

using CollisionCallback = std::function<void(const CollisionEvent&)>;

class PhysicsEngine2D {
public:
    PhysicsEngine2D();
    ~PhysicsEngine2D() = default;

    void SetGravity(const core::Vec2& gravity) { m_gravity = gravity; }
    [[nodiscard]] const core::Vec2& GetGravity() const { return m_gravity; }

    void Step(scene::Scene& scene, float deltaTime);
    void ResetState();

    void SetOnCollisionEnter(CollisionCallback cb) { m_onCollisionEnter = std::move(cb); }
    void SetOnCollisionExit(CollisionCallback cb) { m_onCollisionExit = std::move(cb); }
    void SetOnTriggerEnter(CollisionCallback cb) { m_onTriggerEnter = std::move(cb); }
    void SetOnTriggerExit(CollisionCallback cb) { m_onTriggerExit = std::move(cb); }

    [[nodiscard]] size_t GetActiveBodyCount() const { return m_activeBodyCount; }

private:
    struct PhysicsBody {
        core::UUID uuid;
        scene::RigidbodyType type;
        core::Vec2 position;
        core::Vec2 velocity;
        float mass{1.0f};
        float invMass{1.0f};
        float gravityScale{1.0f};
        core::Vec2 colliderSize{32.0f, 32.0f};
        core::Vec2 colliderOffset{0.0f, 0.0f};
        float restitution{0.0f};
        float friction{0.2f};
        bool isTrigger{false};
    };

    core::Vec2 m_gravity{0.0f, -980.0f}; // 980 pixels/s^2 (~9.8 m/s^2 at 100px/m)
    size_t m_activeBodyCount{0};
    CollisionCallback m_onCollisionEnter;
    CollisionCallback m_onCollisionExit;
    CollisionCallback m_onTriggerEnter;
    CollisionCallback m_onTriggerExit;
    std::set<std::pair<uint64_t, uint64_t>> m_activeCollisions;
    std::set<std::pair<uint64_t, uint64_t>> m_activeTriggers;
};

} // namespace akira::physics

