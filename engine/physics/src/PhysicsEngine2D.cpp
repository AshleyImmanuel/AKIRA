#include "akira/physics/PhysicsEngine2D.hpp"
#include <cmath>
#include <algorithm>

namespace akira::physics {

PhysicsEngine2D::PhysicsEngine2D() = default;

void PhysicsEngine2D::ResetState() {
    m_activeCollisions.clear();
    m_activeTriggers.clear();
}

static std::pair<uint64_t, uint64_t> MakePairKey(core::UUID a, core::UUID b) {
    uint64_t ua = static_cast<uint64_t>(a);
    uint64_t ub = static_cast<uint64_t>(b);
    return ua < ub ? std::make_pair(ua, ub) : std::make_pair(ub, ua);
}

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

    std::set<std::pair<uint64_t, uint64_t>> currentCollisions;
    std::set<std::pair<uint64_t, uint64_t>> currentTriggers;
    std::vector<CollisionEvent> pendingTriggerEnters;
    std::vector<CollisionEvent> pendingCollisionEnters;

    // 3. Collision detection and response (AABB vs AABB)
    for (size_t i = 0; i < bodies.size(); ++i) {
        for (size_t j = i + 1; j < bodies.size(); ++j) {
            auto& a = bodies[i];
            auto& b = bodies[j];

            bool isTrigger = a.isTrigger || b.isTrigger;

            // Static-vs-static pairs never interact; non-triggers require at least one dynamic body
            if (isTrigger) {
                if (a.type == scene::RigidbodyType::Static && b.type == scene::RigidbodyType::Static) continue;
            } else {
                if (a.invMass == 0.0f && b.invMass == 0.0f) continue;
            }

            core::Vec2 centerA = a.position + a.colliderOffset;
            core::Vec2 centerB = b.position + b.colliderOffset;

            core::Vec2 delta = centerB - centerA;
            core::Vec2 halfA = a.colliderSize * 0.5f;
            core::Vec2 halfB = b.colliderSize * 0.5f;

            float overlapX = (halfA.x + halfB.x) - std::abs(delta.x);
            float overlapY = (halfA.y + halfB.y) - std::abs(delta.y);

            if (overlapX > 0.0f && overlapY > 0.0f) {
                // Collision normal points from body A toward body B
                core::Vec2 normal{0.0f, 0.0f};
                float penetration = 0.0f;

                if (overlapX < overlapY) {
                    penetration = overlapX;
                    normal = {delta.x < 0.0f ? -1.0f : 1.0f, 0.0f};
                } else {
                    penetration = overlapY;
                    normal = {0.0f, delta.y < 0.0f ? -1.0f : 1.0f};
                }

                CollisionEvent event{a.uuid, b.uuid, isTrigger, normal, penetration};
                auto pairKey = MakePairKey(a.uuid, b.uuid);

                if (isTrigger) {
                    currentTriggers.insert(pairKey);
                    if (m_activeTriggers.find(pairKey) == m_activeTriggers.end()) {
                        pendingTriggerEnters.push_back(event);
                    }
                } else {
                    // Positional correction
                    float totalInvMass = a.invMass + b.invMass;
                    if (totalInvMass > 0.0001f) {
                        core::Vec2 correction = normal * (penetration / totalInvMass);
                        a.position -= correction * a.invMass;
                        b.position += correction * b.invMass;

                        // Normal impulse resolution
                        core::Vec2 relVelocity = b.velocity - a.velocity;
                        float velAlongNormal = relVelocity.x * normal.x + relVelocity.y * normal.y;

                        if (velAlongNormal < 0.0f) {
                            float restitution = std::max(a.restitution, b.restitution);
                            float jImpulse = -(1.0f + restitution) * velAlongNormal / totalInvMass;
                            core::Vec2 impulse = normal * jImpulse;

                            a.velocity -= impulse * a.invMass;
                            b.velocity += impulse * b.invMass;

                            // Coulomb tangential friction impulse
                            core::Vec2 rvAfter = b.velocity - a.velocity;
                            float rvNormal = rvAfter.x * normal.x + rvAfter.y * normal.y;
                            core::Vec2 tangent = rvAfter - normal * rvNormal;
                            if (tangent.LengthSquared() > 1e-6f) {
                                tangent = tangent.Normalized();
                                float jt = -(rvAfter.x * tangent.x + rvAfter.y * tangent.y) / totalInvMass;
                                float mu = std::sqrt(std::max(0.0f, a.friction) * std::max(0.0f, b.friction));
                                float maxFriction = std::abs(jImpulse) * mu;
                                jt = std::clamp(jt, -maxFriction, maxFriction);

                                core::Vec2 frictionImpulse = tangent * jt;
                                a.velocity -= frictionImpulse * a.invMass;
                                b.velocity += frictionImpulse * b.invMass;
                            }
                        }
                    }

                    currentCollisions.insert(pairKey);
                    if (m_activeCollisions.find(pairKey) == m_activeCollisions.end()) {
                        pendingCollisionEnters.push_back(event);
                    }
                }
            }
        }
    }

    // 4. Write back synchronized positions and velocities to Scene entities before callbacks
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

    // 5. Dispatch Enter & Exit events
    if (m_onCollisionExit) {
        for (const auto& prevKey : m_activeCollisions) {
            if (currentCollisions.find(prevKey) == currentCollisions.end()) {
                if (scene.FindEntityByUUID(core::UUID(prevKey.first)).IsValid() &&
                    scene.FindEntityByUUID(core::UUID(prevKey.second)).IsValid()) {
                    m_onCollisionExit(CollisionEvent{core::UUID(prevKey.first), core::UUID(prevKey.second), false, {0.0f, 0.0f}, 0.0f});
                }
            }
        }
    }
    if (m_onTriggerExit) {
        for (const auto& prevKey : m_activeTriggers) {
            if (currentTriggers.find(prevKey) == currentTriggers.end()) {
                if (scene.FindEntityByUUID(core::UUID(prevKey.first)).IsValid() &&
                    scene.FindEntityByUUID(core::UUID(prevKey.second)).IsValid()) {
                    m_onTriggerExit(CollisionEvent{core::UUID(prevKey.first), core::UUID(prevKey.second), true, {0.0f, 0.0f}, 0.0f});
                }
            }
        }
    }

    m_activeCollisions = std::move(currentCollisions);
    m_activeTriggers = std::move(currentTriggers);

    if (m_onCollisionEnter) {
        for (const auto& ev : pendingCollisionEnters) {
            m_onCollisionEnter(ev);
        }
    }
    if (m_onTriggerEnter) {
        for (const auto& ev : pendingTriggerEnters) {
            m_onTriggerEnter(ev);
        }
    }
}

} // namespace akira::physics
