#pragma once

#include "akira/scene/Components.hpp"
#include "akira/scene/Entity.hpp"
#include "akira/core/UUID.hpp"
#include "akira/renderer/SpriteRenderer.hpp"

#include <unordered_map>
#include <vector>
#include <optional>
#include <string>

namespace akira::scene {

struct EntityRecord {
    core::UUID uuid{core::UUID::Empty};
    TagComponent tag;
    TransformComponent transform;
    std::optional<SpriteRendererComponent> spriteRenderer;
    std::optional<Camera2DComponent> camera;
    std::optional<Rigidbody2DComponent> rigidbody;
    std::optional<BoxCollider2DComponent> boxCollider;
    std::optional<ScriptComponent> script;
    std::optional<AudioSourceComponent> audioSource;
    std::optional<AnimationPlayerComponent> animationPlayer;
};

class Scene {
public:
    Scene();
    ~Scene();

    Entity CreateEntity(const std::string& name = "Entity");
    Entity CreateEntityWithUUID(core::UUID uuid, const std::string& name = "Entity");
    void DestroyEntity(Entity entity);

    [[nodiscard]] Entity FindEntityByUUID(core::UUID uuid);
    [[nodiscard]] Entity FindEntityByTag(const std::string& tag);
    [[nodiscard]] std::vector<Entity> GetAllEntities();
    [[nodiscard]] size_t GetEntityCount() const { return m_entities.size(); }

    void OnUpdate(float deltaTime);
    void OnRender(renderer::SpriteRenderer& renderer);

    // Internal component accessors used by Entity wrapper
    [[nodiscard]] EntityRecord* GetRecord(core::UUID id);
    [[nodiscard]] const EntityRecord* GetRecord(core::UUID id) const;

private:
    std::unordered_map<core::UUID, EntityRecord> m_entities;
    std::vector<core::UUID> m_order;
};

// =============================================================================
// Entity Template Implementations
// =============================================================================

inline core::UUID Entity::GetUUID() const {
    return m_id;
}

inline bool Entity::IsValid() const {
    return m_scene != nullptr && m_id != core::UUID::Empty && m_scene->GetRecord(m_id) != nullptr;
}

inline const std::string& Entity::GetTag() const {
    const auto* rec = m_scene->GetRecord(m_id);
    static const std::string s_empty;
    return rec ? rec->tag.tag : s_empty;
}

inline void Entity::SetTag(std::string_view tag) {
    auto* rec = m_scene->GetRecord(m_id);
    if (rec) {
        rec->tag.tag = tag;
    }
}

template <typename T, typename... Args>
T& Entity::AddComponent(Args&&... args) {
    auto* rec = m_scene->GetRecord(m_id);
    if (!rec) {
        throw std::runtime_error("Attempted AddComponent on invalid entity");
    }

    if constexpr (std::is_same_v<T, TransformComponent>) {
        rec->transform = TransformComponent(std::forward<Args>(args)...);
        return rec->transform;
    } else if constexpr (std::is_same_v<T, SpriteRendererComponent>) {
        rec->spriteRenderer.emplace(std::forward<Args>(args)...);
        return *rec->spriteRenderer;
    } else if constexpr (std::is_same_v<T, Camera2DComponent>) {
        rec->camera.emplace(std::forward<Args>(args)...);
        return *rec->camera;
    } else if constexpr (std::is_same_v<T, Rigidbody2DComponent>) {
        rec->rigidbody.emplace(std::forward<Args>(args)...);
        return *rec->rigidbody;
    } else if constexpr (std::is_same_v<T, BoxCollider2DComponent>) {
        rec->boxCollider.emplace(std::forward<Args>(args)...);
        return *rec->boxCollider;
    } else if constexpr (std::is_same_v<T, ScriptComponent>) {
        rec->script.emplace(std::forward<Args>(args)...);
        return *rec->script;
    } else if constexpr (std::is_same_v<T, AudioSourceComponent>) {
        rec->audioSource.emplace(std::forward<Args>(args)...);
        return *rec->audioSource;
    } else if constexpr (std::is_same_v<T, AnimationPlayerComponent>) {
        rec->animationPlayer.emplace(std::forward<Args>(args)...);
        return *rec->animationPlayer;
    } else {
        static_assert(!sizeof(T), "Unsupported component type in AddComponent");
    }
}

template <typename T>
T& Entity::GetComponent() {
    auto* rec = m_scene->GetRecord(m_id);
    if (!rec) throw std::runtime_error("Entity does not exist");

    if constexpr (std::is_same_v<T, IDComponent>) {
        static IDComponent idComp;
        idComp.id = rec->uuid;
        return idComp;
    } else if constexpr (std::is_same_v<T, TagComponent>) {
        return rec->tag;
    } else if constexpr (std::is_same_v<T, TransformComponent>) {
        return rec->transform;
    } else if constexpr (std::is_same_v<T, SpriteRendererComponent>) {
        if (!rec->spriteRenderer) throw std::runtime_error("Entity missing SpriteRendererComponent");
        return *rec->spriteRenderer;
    } else if constexpr (std::is_same_v<T, Camera2DComponent>) {
        if (!rec->camera) throw std::runtime_error("Entity missing Camera2DComponent");
        return *rec->camera;
    } else if constexpr (std::is_same_v<T, Rigidbody2DComponent>) {
        if (!rec->rigidbody) throw std::runtime_error("Entity missing Rigidbody2DComponent");
        return *rec->rigidbody;
    } else if constexpr (std::is_same_v<T, BoxCollider2DComponent>) {
        if (!rec->boxCollider) throw std::runtime_error("Entity missing BoxCollider2DComponent");
        return *rec->boxCollider;
    } else if constexpr (std::is_same_v<T, ScriptComponent>) {
        if (!rec->script) throw std::runtime_error("Entity missing ScriptComponent");
        return *rec->script;
    } else if constexpr (std::is_same_v<T, AudioSourceComponent>) {
        if (!rec->audioSource) throw std::runtime_error("Entity missing AudioSourceComponent");
        return *rec->audioSource;
    } else if constexpr (std::is_same_v<T, AnimationPlayerComponent>) {
        if (!rec->animationPlayer) throw std::runtime_error("Entity missing AnimationPlayerComponent");
        return *rec->animationPlayer;
    } else {
        static_assert(!sizeof(T), "Unsupported component type in GetComponent");
    }
}

template <typename T>
const T& Entity::GetComponent() const {
    const auto* rec = m_scene->GetRecord(m_id);
    if (!rec) throw std::runtime_error("Entity does not exist");

    if constexpr (std::is_same_v<T, TagComponent>) {
        return rec->tag;
    } else if constexpr (std::is_same_v<T, TransformComponent>) {
        return rec->transform;
    } else if constexpr (std::is_same_v<T, SpriteRendererComponent>) {
        if (!rec->spriteRenderer) throw std::runtime_error("Entity missing SpriteRendererComponent");
        return *rec->spriteRenderer;
    } else if constexpr (std::is_same_v<T, Camera2DComponent>) {
        if (!rec->camera) throw std::runtime_error("Entity missing Camera2DComponent");
        return *rec->camera;
    } else if constexpr (std::is_same_v<T, Rigidbody2DComponent>) {
        if (!rec->rigidbody) throw std::runtime_error("Entity missing Rigidbody2DComponent");
        return *rec->rigidbody;
    } else if constexpr (std::is_same_v<T, BoxCollider2DComponent>) {
        if (!rec->boxCollider) throw std::runtime_error("Entity missing BoxCollider2DComponent");
        return *rec->boxCollider;
    } else if constexpr (std::is_same_v<T, ScriptComponent>) {
        if (!rec->script) throw std::runtime_error("Entity missing ScriptComponent");
        return *rec->script;
    } else if constexpr (std::is_same_v<T, AudioSourceComponent>) {
        if (!rec->audioSource) throw std::runtime_error("Entity missing AudioSourceComponent");
        return *rec->audioSource;
    } else if constexpr (std::is_same_v<T, AnimationPlayerComponent>) {
        if (!rec->animationPlayer) throw std::runtime_error("Entity missing AnimationPlayerComponent");
        return *rec->animationPlayer;
    } else {
        static_assert(!sizeof(T), "Unsupported component type in GetComponent");
    }
}

template <typename T>
bool Entity::HasComponent() const {
    const auto* rec = m_scene->GetRecord(m_id);
    if (!rec) return false;

    if constexpr (std::is_same_v<T, IDComponent> || std::is_same_v<T, TagComponent> || std::is_same_v<T, TransformComponent>) {
        return true;
    } else if constexpr (std::is_same_v<T, SpriteRendererComponent>) {
        return rec->spriteRenderer.has_value();
    } else if constexpr (std::is_same_v<T, Camera2DComponent>) {
        return rec->camera.has_value();
    } else if constexpr (std::is_same_v<T, Rigidbody2DComponent>) {
        return rec->rigidbody.has_value();
    } else if constexpr (std::is_same_v<T, BoxCollider2DComponent>) {
        return rec->boxCollider.has_value();
    } else if constexpr (std::is_same_v<T, ScriptComponent>) {
        return rec->script.has_value();
    } else if constexpr (std::is_same_v<T, AudioSourceComponent>) {
        return rec->audioSource.has_value();
    } else if constexpr (std::is_same_v<T, AnimationPlayerComponent>) {
        return rec->animationPlayer.has_value();
    } else {
        return false;
    }
}

template <typename T>
void Entity::RemoveComponent() {
    auto* rec = m_scene->GetRecord(m_id);
    if (!rec) return;

    if constexpr (std::is_same_v<T, SpriteRendererComponent>) {
        rec->spriteRenderer.reset();
    } else if constexpr (std::is_same_v<T, Camera2DComponent>) {
        rec->camera.reset();
    } else if constexpr (std::is_same_v<T, Rigidbody2DComponent>) {
        rec->rigidbody.reset();
    } else if constexpr (std::is_same_v<T, BoxCollider2DComponent>) {
        rec->boxCollider.reset();
    } else if constexpr (std::is_same_v<T, ScriptComponent>) {
        rec->script.reset();
    } else if constexpr (std::is_same_v<T, AudioSourceComponent>) {
        rec->audioSource.reset();
    } else if constexpr (std::is_same_v<T, AnimationPlayerComponent>) {
        rec->animationPlayer.reset();
    }
}

} // namespace akira::scene
