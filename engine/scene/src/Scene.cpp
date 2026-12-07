#include "akira/scene/Scene.hpp"
#include "akira/core/Log.hpp"
#include <algorithm>

namespace akira::scene {

Scene::Scene() = default;

Scene::~Scene() {
    m_entities.clear();
    m_order.clear();
}

Entity Scene::CreateEntity(const std::string& name) {
    return CreateEntityWithUUID(core::UUID(), name);
}

Entity Scene::CreateEntityWithUUID(core::UUID uuid, const std::string& name) {
    EntityRecord record;
    record.uuid = uuid;
    record.tag = TagComponent(name);
    record.transform = TransformComponent();

    m_entities[uuid] = record;
    m_order.push_back(uuid);

    return Entity(uuid, this);
}

void Scene::DestroyEntity(Entity entity) {
    if (!entity.IsValid()) return;

    core::UUID id = entity.GetUUID();
    m_entities.erase(id);
    m_order.erase(std::remove(m_order.begin(), m_order.end(), id), m_order.end());
}

Entity Scene::FindEntityByUUID(core::UUID uuid) {
    if (m_entities.find(uuid) != m_entities.end()) {
        return Entity(uuid, this);
    }
    return Entity(core::UUID::Empty, nullptr);
}

Entity Scene::FindEntityByTag(const std::string& tag) {
    for (const auto& id : m_order) {
        auto it = m_entities.find(id);
        if (it != m_entities.end() && it->second.tag.tag == tag) {
            return Entity(id, this);
        }
    }
    return Entity(core::UUID::Empty, nullptr);
}

std::vector<Entity> Scene::GetAllEntities() {
    std::vector<Entity> result;
    result.reserve(m_order.size());
    for (const auto& id : m_order) {
        if (m_entities.find(id) != m_entities.end()) {
            result.emplace_back(id, this);
        }
    }
    return result;
}

EntityRecord* Scene::GetRecord(core::UUID id) {
    auto it = m_entities.find(id);
    return it != m_entities.end() ? &it->second : nullptr;
}

const EntityRecord* Scene::GetRecord(core::UUID id) const {
    auto it = m_entities.find(id);
    return it != m_entities.end() ? &it->second : nullptr;
}

void Scene::OnUpdate(float deltaTime) {
    // Process scripts, animations, and movement logic
    for (const auto& id : m_order) {
        auto it = m_entities.find(id);
        if (it == m_entities.end()) continue;
        auto& record = it->second;

        // Apply simple velocity if rigidbody exists and is dynamic
        if (record.rigidbody && record.rigidbody->type == RigidbodyType::Dynamic) {
            record.transform.position += record.rigidbody->linearVelocity * deltaTime;
        }
    }
}

void Scene::OnRender(renderer::SpriteRenderer& renderer) {
    // Collect and sort visible sprites by sorting layer
    struct RenderItem {
        core::Vec2 position;
        float rotation;
        core::Vec2 size;
        core::Color4 color;
        std::string textureAssetId;
        int sortingLayer;
    };

    std::vector<RenderItem> renderQueue;
    renderQueue.reserve(m_entities.size());

    for (const auto& id : m_order) {
        auto it = m_entities.find(id);
        if (it == m_entities.end()) continue;
        const auto& record = it->second;

        if (record.spriteRenderer) {
            renderQueue.push_back({
                record.transform.position,
                record.transform.rotation,
                record.transform.scale,
                record.spriteRenderer->color,
                record.spriteRenderer->textureAssetId,
                record.spriteRenderer->sortingLayer
            });
        }
    }

    std::sort(renderQueue.begin(), renderQueue.end(), [](const RenderItem& a, const RenderItem& b) {
        return a.sortingLayer < b.sortingLayer;
    });

    for (const auto& item : renderQueue) {
        renderer.DrawQuad(item.position, item.size, item.color, item.rotation);
    }
}

} // namespace akira::scene

