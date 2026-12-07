#pragma once

#include "akira/core/UUID.hpp"
#include "akira/core/Math.hpp"
#include <string>

namespace akira::scene {

struct IDComponent {
    core::UUID id;

    IDComponent() = default;
    explicit IDComponent(core::UUID in_id) : id(in_id) {}
};

struct TagComponent {
    std::string tag{"Entity"};

    TagComponent() = default;
    explicit TagComponent(std::string in_tag) : tag(std::move(in_tag)) {}
};

struct TransformComponent {
    core::Vec2 position{0.0f, 0.0f};
    float rotation{0.0f}; // In degrees
    core::Vec2 scale{1.0f, 1.0f};

    TransformComponent() = default;
    TransformComponent(const core::Vec2& in_pos, float in_rot = 0.0f, const core::Vec2& in_scale = {1.0f, 1.0f})
        : position(in_pos), rotation(in_rot), scale(in_scale) {}

    [[nodiscard]] core::Mat4 GetTransform() const {
        if (rotation != 0.0f) {
            return core::Mat4::Translation(position.x, position.y) *
                   core::Mat4::RotationZ(rotation) *
                   core::Mat4::Scale(scale.x, scale.y);
        }
        return core::Mat4::Translation(position.x, position.y) * core::Mat4::Scale(scale.x, scale.y);
    }
};

struct SpriteRendererComponent {
    core::Color4 color{core::Color4::White()};
    std::string textureAssetId;
    int sortingLayer{0};

    SpriteRendererComponent() = default;
    explicit SpriteRendererComponent(const core::Color4& in_color) : color(in_color) {}
    SpriteRendererComponent(const core::Color4& in_color, std::string in_textureAssetId, int in_layer = 0)
        : color(in_color), textureAssetId(std::move(in_textureAssetId)), sortingLayer(in_layer) {}
};

struct Camera2DComponent {
    float zoom{1.0f};
    bool isPrimary{true};
    core::Color4 clearColor{core::Color4::AkiraDark()};

    Camera2DComponent() = default;
    explicit Camera2DComponent(float in_zoom, bool in_primary = true)
        : zoom(in_zoom), isPrimary(in_primary) {}
};

enum class RigidbodyType {
    Static = 0,
    Kinematic,
    Dynamic
};

struct Rigidbody2DComponent {
    RigidbodyType type{RigidbodyType::Dynamic};
    float mass{1.0f};
    float gravityScale{1.0f};
    core::Vec2 linearVelocity{0.0f, 0.0f};
    bool fixedRotation{true};

    Rigidbody2DComponent() = default;
    explicit Rigidbody2DComponent(RigidbodyType in_type) : type(in_type) {}
};

struct BoxCollider2DComponent {
    core::Vec2 size{32.0f, 32.0f};
    core::Vec2 offset{0.0f, 0.0f};
    float density{1.0f};
    float friction{0.2f};
    float restitution{0.0f};
    bool isTrigger{false};

    BoxCollider2DComponent() = default;
    explicit BoxCollider2DComponent(const core::Vec2& in_size, bool in_trigger = false)
        : size(in_size), isTrigger(in_trigger) {}
};

struct ScriptComponent {
    std::string className;
    bool enabled{true};

    ScriptComponent() = default;
    explicit ScriptComponent(std::string in_className) : className(std::move(in_className)) {}
};

struct AudioSourceComponent {
    int soundEffect{0}; // 0=Jump, 1=Collect, 2=HazardHit, 3=LevelWin
    float volume{1.0f};
    bool playOnStart{false};
    bool loop{false};

    AudioSourceComponent() = default;
    explicit AudioSourceComponent(int in_effect, bool in_playOnStart = false)
        : soundEffect(in_effect), playOnStart(in_playOnStart) {}
};

struct AnimationPlayerComponent {
    std::string defaultClip{"Idle"};
    float frameDuration{0.25f};
    bool playing{true};
    bool loop{true};

    AnimationPlayerComponent() = default;
    explicit AnimationPlayerComponent(std::string in_clip, float in_frameDur = 0.25f, bool in_loop = true)
        : defaultClip(std::move(in_clip)), frameDuration(in_frameDur), loop(in_loop) {}
};

} // namespace akira::scene

