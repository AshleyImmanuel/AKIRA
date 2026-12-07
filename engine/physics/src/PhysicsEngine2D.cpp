#include "akira/physics/PhysicsEngine2D.hpp"
#include <cmath>
#include <algorithm>

namespace akira::physics {

PhysicsEngine2D::PhysicsEngine2D() = default;

void PhysicsEngine2D::Step(scene::Scene& scene, float deltaTime) {
    if (deltaTime <= 0.0001f) return;

    std::vector<PhysicsBody> bodies;
    auto entities = scene.GetAllEntities();

    // 1. Collect all entities with physics components
    for (auto& entity : entities) {
        if (!entity.HasComponent<scene::TransformComponent>()) continue;
        const auto& tc = entity.GetComponent<scene::TransformComponent>();

        PhysicsBody body;
        body.uuid = entity.GetUUID();
        body.position = tc.position;

        if (entity.HasComponent<scene::Rigidbody2DComponent>()) {
            const auto& rb = entity.GetComponent<scene::Rigidbody2DComponent>();
            body.type = rb.type;
            body.velocity = rb.linearVelocity;
            body.mass = rb.mass > 0.0001f ? rb.mass : 1.0f;
            body.invMass = (rb.type == scene::RigidbodyType::Dynamic) ? (1.0f / body.mass) : 0.0f;
            body.gravityScale = rb.gravityScale;
        } else {
            // Entities with only colliders are treated as static world geometry
            body.type = scene::RigidbodyType::Static;
            body.velocity = {0.0f, 0.0f};
            body.mass = 0.0f;
            body.invMass = 0.0f;
            body.gravityScale = 0.0f;
        }

        if (entity.HasComponent<scene::BoxCollider2DComponent>()) {
            const auto& bc = entity.GetComponent<scene::BoxCollider2DComponent>();
            body.colliderSize = bc.size;
            body.colliderOffset = bc.offset;
            body.restitution = bc.restitution;
            body.friction = bc.friction;
            body.isTrigger = bc.isTrigger;
        } else {
            body.colliderSize = tc.scale;
            body.colliderOffset = {0.0f, 0.0f};
            body.restitution = 0.0f;
            body.friction = 0.2f;
            body.isTrigger = false;
        }

        bodies.push_back(body);
    }

    m_activeBodyCount = bodies.size();

    // 2. Apply forces & integrate velocities for dynamic bodies
    for (auto& body : bodies) {
        if (body.type == scene::RigidbodyType::Dynamic) {
            body.velocity += m_gravity * (body.gravityScale * deltaTime);
            body.position += body.velocity * deltaTime;
        } else if (body.type == scene::RigidbodyType::Kinematic) {
            body.position += body.velocity * deltaTime;
        }
    }

    // 3. Collision detection and response (AABB vs AABB)
    for (size_t i = 0; i < bodies.size(); ++i) {
        for (size_t j = i + 1; j < bodies.size(); ++j) {
            auto& a = bodies[i];
            auto& b = bodies[j];

            // Two static bodies never collide with each other
            if (a.invMass == 0.0f && b.invMass == 0.0f) continue;

            core::Vec2 centerA = a.position + a.colliderOffset;
            core::Vec2 centerB = b.position + b.colliderOffset;

            core::Vec2 delta = centerB - centerA;
            core::Vec2 halfA = a.colliderSize * 0.5f;
            core::Vec2 halfB = b.colliderSize * 0.5f;

            float overlapX = (halfA.x + halfB.x) - std::abs(delta.x);
            float overlapY = (halfA.y + halfB.y) - std::abs(delta.y);

            if (overlapX > 0.0f && overlapY > 0.0f) {
                // Collision detected!
                core::Vec2 normal{0.0f, 0.0f};
                float penetration = 0.0f;

                if (overlapX < overlapY) {
                    penetration = overlapX;
                    normal = {delta.x < 0.0f ? 1.0f : -1.0f, 0.0f};
                } else {
                    penetration = overlapY;
                    normal = {0.0f, delta.y < 0.0f ? 1.0f : -1.0f};
                }

                bool isTrigger = a.isTrigger || b.isTrigger;
                CollisionEvent event{a.uuid, b.uuid, isTrigger, normal, penetration};

                if (isTrigger) {
                    if (m_onTriggerEnter) m_onTriggerEnter(event);
                } else {
                    // Positional correction
                    float totalInvMass = a.invMass + b.invMass;
                    if (totalInvMass > 0.0001f) {
                        core::Vec2 correction = normal * (penetration / totalInvMass);
                        a.position += correction * a.invMass;
                        b.position -= correction * b.invMass;

                        // Impulse resolution
                        core::Vec2 relVelocity = b.velocity - a.velocity;
                        float velAlongNormal = relVelocity.x * normal.x + relVelocity.y * normal.y;

                        if (velAlongNormal < 0.0f) {
                            float restitution = std::max(a.restitution, b.restitution);
                            float jImpulse = -(1.0f + restitution) * velAlongNormal / totalInvMass;
                            core::Vec2 impulse = normal * jImpulse;

                            a.velocity -= impulse * a.invMass;
                            b.velocity += impulse * b.invMass;
                        }
                    }

                    if (m_onCollisionEnter) m_onCollisionEnter(event);
                }
            }
        }
    }

    // 4. Write back synchronized positions and velocities to Scene entities
    for (const auto& body : bodies) {
        scene::Entity entity = scene.FindEntityByUUID(body.uuid);
        if (!entity.IsValid()) continue;

        auto& tc = entity.GetComponent<scene::TransformComponent>();
        tc.position = body.position;

        if (entity.HasComponent<scene::Rigidbody2DComponent>()) {
            auto& rb = entity.GetComponent<scene::Rigidbody2DComponent>();
            rb.linearVelocity = body.velocity;
        }
    }
}

} // namespace akira::physics
