#pragma once

#include "akira/scene/Components.hpp"
#include "akira/core/UUID.hpp"
#include <string_view>

namespace akira::scene {

class Scene;

class Entity {
public:
    Entity() = default;
    Entity(core::UUID id, Scene* scene);

    [[nodiscard]] bool IsValid() const;
    [[nodiscard]] core::UUID GetUUID() const;
    [[nodiscard]] const std::string& GetTag() const;
    void SetTag(std::string_view tag);

    template <typename T, typename... Args>
    T& AddComponent(Args&&... args);

    template <typename T>
    [[nodiscard]] T& GetComponent();

    template <typename T>
    [[nodiscard]] const T& GetComponent() const;

    template <typename T>
    [[nodiscard]] bool HasComponent() const;

    template <typename T>
    void RemoveComponent();

    bool operator==(const Entity& other) const {
        return m_id == other.m_id && m_scene == other.m_scene;
    }
    bool operator!=(const Entity& other) const {
        return !(*this == other);
    }

private:
    core::UUID m_id{core::UUID::Empty};
    Scene* m_scene{nullptr};
};

} // namespace akira::scene
