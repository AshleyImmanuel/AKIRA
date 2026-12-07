#include "akira/scene/Prefab.hpp"
#include "akira/core/Log.hpp"
#include "akira/core/json.hpp"

#include <fstream>
#include <sstream>

using json = nlohmann::ordered_json;

namespace akira::scene {

bool Prefab::SavePrefab(Entity entity, const std::filesystem::path& filePath) {
    if (!entity.IsValid()) return false;

    json root;
    root["prefab_version"] = "1.0.0";
    root["tag"] = entity.GetTag();

    if (entity.HasComponent<TransformComponent>()) {
        const auto& tc = entity.GetComponent<TransformComponent>();
        root["transform"] = {
            {"position", {tc.position.x, tc.position.y}},
            {"rotation", tc.rotation},
            {"scale", {tc.scale.x, tc.scale.y}}
        };
    }

    if (entity.HasComponent<SpriteRendererComponent>()) {
        const auto& sc = entity.GetComponent<SpriteRendererComponent>();
        root["sprite_renderer"] = {
            {"color", {sc.color.r, sc.color.g, sc.color.b, sc.color.a}},
            {"texture_asset_id", sc.textureAssetId},
            {"sorting_layer", sc.sortingLayer}
        };
    }

    if (entity.HasComponent<Camera2DComponent>()) {
        const auto& cc = entity.GetComponent<Camera2DComponent>();
        root["camera_2d"] = {
            {"zoom", cc.zoom},
            {"is_primary", cc.isPrimary},
            {"clear_color", {cc.clearColor.r, cc.clearColor.g, cc.clearColor.b, cc.clearColor.a}}
        };
    }

    if (entity.HasComponent<Rigidbody2DComponent>()) {
        const auto& rc = entity.GetComponent<Rigidbody2DComponent>();
        root["rigidbody_2d"] = {
            {"type", static_cast<int>(rc.type)},
            {"mass", rc.mass},
            {"gravity_scale", rc.gravityScale},
            {"fixed_rotation", rc.fixedRotation}
        };
    }

    if (entity.HasComponent<BoxCollider2DComponent>()) {
        const auto& bc = entity.GetComponent<BoxCollider2DComponent>();
        root["box_collider_2d"] = {
            {"size", {bc.size.x, bc.size.y}},
            {"offset", {bc.offset.x, bc.offset.y}},
            {"density", bc.density},
            {"friction", bc.friction},
            {"restitution", bc.restitution},
            {"is_trigger", bc.isTrigger}
        };
    }

    if (entity.HasComponent<ScriptComponent>()) {
        const auto& sc = entity.GetComponent<ScriptComponent>();
        root["script"] = {
            {"class_name", sc.className},
            {"enabled", sc.enabled}
        };
    }

    if (entity.HasComponent<AudioSourceComponent>()) {
        const auto& ac = entity.GetComponent<AudioSourceComponent>();
        root["audio_source"] = {
            {"sound_effect", ac.soundEffect},
            {"volume", ac.volume},
            {"play_on_start", ac.playOnStart},
            {"loop", ac.loop}
        };
    }

    if (entity.HasComponent<AnimationPlayerComponent>()) {
        const auto& ap = entity.GetComponent<AnimationPlayerComponent>();
        root["animation_player"] = {
            {"default_clip", ap.defaultClip},
            {"frame_duration", ap.frameDuration},
            {"playing", ap.playing},
            {"loop", ap.loop}
        };
    }

    std::filesystem::create_directories(filePath.parent_path());
    std::ofstream file(filePath);
    if (!file.is_open()) return false;
    file << root.dump(4);
    core::Logger::Info("Saved prefab to: {}", filePath.string());
    return true;
}

Entity Prefab::Instantiate(Scene& scene, const std::filesystem::path& filePath) {
    if (!std::filesystem::exists(filePath)) return Entity();

    std::ifstream file(filePath);
    if (!file.is_open()) return Entity();

    std::stringstream buffer;
    buffer << file.rdbuf();
    return InstantiateFromString(scene, buffer.str());
}

Entity Prefab::InstantiateFromString(Scene& scene, std::string_view jsonString) {
    try {
        json root = json::parse(jsonString);
        std::string tag = root.value("tag", "PrefabEntity");

        // Fresh new entity with a new random UUID
        Entity entity = scene.CreateEntity(tag);

        if (root.contains("transform")) {
            const auto& t = root["transform"];
            auto& tc = entity.GetComponent<TransformComponent>();
            if (t.contains("position") && t["position"].is_array() && t["position"].size() >= 2) {
                tc.position = {t["position"][0].get<float>(), t["position"][1].get<float>()};
            }
            tc.rotation = t.value("rotation", 0.0f);
            if (t.contains("scale") && t["scale"].is_array() && t["scale"].size() >= 2) {
                tc.scale = {t["scale"][0].get<float>(), t["scale"][1].get<float>()};
            }
        }

        if (root.contains("sprite_renderer")) {
            const auto& s = root["sprite_renderer"];
            auto& sc = entity.AddComponent<SpriteRendererComponent>();
            if (s.contains("color") && s["color"].is_array() && s["color"].size() >= 4) {
                sc.color = {
                    s["color"][0].get<float>(),
                    s["color"][1].get<float>(),
                    s["color"][2].get<float>(),
                    s["color"][3].get<float>()
                };
            }
            sc.textureAssetId = s.value("texture_asset_id", "");
            sc.sortingLayer = s.value("sorting_layer", 0);
        }

        if (root.contains("camera_2d")) {
            const auto& c = root["camera_2d"];
            auto& cc = entity.AddComponent<Camera2DComponent>();
            cc.zoom = c.value("zoom", 1.0f);
            cc.isPrimary = c.value("is_primary", true);
            if (c.contains("clear_color") && c["clear_color"].is_array() && c["clear_color"].size() >= 4) {
                cc.clearColor = {
                    c["clear_color"][0].get<float>(),
                    c["clear_color"][1].get<float>(),
                    c["clear_color"][2].get<float>(),
                    c["clear_color"][3].get<float>()
                };
            }
        }

        if (root.contains("rigidbody_2d")) {
            const auto& r = root["rigidbody_2d"];
            auto& rc = entity.AddComponent<Rigidbody2DComponent>();
            rc.type = static_cast<RigidbodyType>(r.value("type", 2));
            rc.mass = r.value("mass", 1.0f);
            rc.gravityScale = r.value("gravity_scale", 1.0f);
            rc.fixedRotation = r.value("fixed_rotation", true);
        }

        if (root.contains("box_collider_2d")) {
            const auto& b = root["box_collider_2d"];
            auto& bc = entity.AddComponent<BoxCollider2DComponent>();
            if (b.contains("size") && b["size"].is_array() && b["size"].size() >= 2) {
                bc.size = {b["size"][0].get<float>(), b["size"][1].get<float>()};
            }
            if (b.contains("offset") && b["offset"].is_array() && b["offset"].size() >= 2) {
                bc.offset = {b["offset"][0].get<float>(), b["offset"][1].get<float>()};
            }
            bc.density = b.value("density", 1.0f);
            bc.friction = b.value("friction", 0.2f);
            bc.restitution = b.value("restitution", 0.0f);
            bc.isTrigger = b.value("is_trigger", false);
        }

        if (root.contains("script")) {
            const auto& sc = root["script"];
            auto& comp = entity.AddComponent<ScriptComponent>(sc.value("class_name", ""));
            comp.enabled = sc.value("enabled", true);
        }

        if (root.contains("audio_source")) {
            const auto& a = root["audio_source"];
            auto& comp = entity.AddComponent<AudioSourceComponent>();
            comp.soundEffect = a.value("sound_effect", 0);
            comp.volume = a.value("volume", 1.0f);
            comp.playOnStart = a.value("play_on_start", false);
            comp.loop = a.value("loop", false);
        }

        if (root.contains("animation_player")) {
            const auto& ap = root["animation_player"];
            auto& comp = entity.AddComponent<AnimationPlayerComponent>();
            comp.defaultClip = ap.value("default_clip", "Idle");
            comp.frameDuration = ap.value("frame_duration", 0.25f);
            comp.playing = ap.value("playing", true);
            comp.loop = ap.value("loop", true);
        }

        core::Logger::Info("Instantiated prefab entity '{}' (UUID: {})", tag, entity.GetUUID().ToString());
        return entity;
    } catch (...) {
        return Entity();
    }
}

} // namespace akira::scene

