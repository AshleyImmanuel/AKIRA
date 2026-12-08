#include "akira/scripting/ScriptEngine.hpp"
#include "akira/audio/AudioEngine.hpp"
#include "akira/core/Log.hpp"
#include "akira/platform/Window.hpp"
#include <vector>

namespace akira::scripting {

extern "C" {

static scene::Entity ResolveEntity(uint64_t entityId) {
    const auto& ctx = ScriptEngine::GetContext();
    if (!ctx.activeScene || entityId == 0) return {};
    return ctx.activeScene->FindEntityByUUID(core::UUID(entityId));
}

void Akira_Entity_GetPosition(uint64_t entityId, float* outX, float* outY) {
    scene::Entity entity = ResolveEntity(entityId);
    if (entity.IsValid() && entity.HasComponent<scene::TransformComponent>()) {
        const auto& pos = entity.GetComponent<scene::TransformComponent>().position;
        if (outX) *outX = pos.x;
        if (outY) *outY = pos.y;
        return;
    }
    if (outX) *outX = 0.0f;
    if (outY) *outY = 0.0f;
}

void Akira_Entity_SetPosition(uint64_t entityId, float x, float y) {
    scene::Entity entity = ResolveEntity(entityId);
    if (entity.IsValid() && entity.HasComponent<scene::TransformComponent>()) {
        entity.GetComponent<scene::TransformComponent>().position = {x, y};
    }
}

float Akira_Entity_GetRotation(uint64_t entityId) {
    scene::Entity entity = ResolveEntity(entityId);
    if (entity.IsValid() && entity.HasComponent<scene::TransformComponent>()) {
        return entity.GetComponent<scene::TransformComponent>().rotation;
    }
    return 0.0f;
}

void Akira_Entity_SetRotation(uint64_t entityId, float degrees) {
    scene::Entity entity = ResolveEntity(entityId);
    if (entity.IsValid() && entity.HasComponent<scene::TransformComponent>()) {
        entity.GetComponent<scene::TransformComponent>().rotation = degrees;
    }
}

void Akira_Entity_GetVelocity(uint64_t entityId, float* outVx, float* outVy) {
    scene::Entity entity = ResolveEntity(entityId);
    if (entity.IsValid() && entity.HasComponent<scene::Rigidbody2DComponent>()) {
        const auto& vel = entity.GetComponent<scene::Rigidbody2DComponent>().linearVelocity;
        if (outVx) *outVx = vel.x;
        if (outVy) *outVy = vel.y;
        return;
    }
    if (outVx) *outVx = 0.0f;
    if (outVy) *outVy = 0.0f;
}

void Akira_Entity_SetVelocity(uint64_t entityId, float vx, float vy) {
    scene::Entity entity = ResolveEntity(entityId);
    if (entity.IsValid() && entity.HasComponent<scene::Rigidbody2DComponent>()) {
        entity.GetComponent<scene::Rigidbody2DComponent>().linearVelocity = {vx, vy};
    }
}

uint64_t Akira_Entity_FindByTag(const char* tag) {
    const auto& ctx = ScriptEngine::GetContext();
    if (!ctx.activeScene || !tag) return 0;
    scene::Entity found = ctx.activeScene->FindEntityByTag(tag);
    return found.IsValid() ? static_cast<uint64_t>(found.GetUUID()) : 0;
}

void Akira_Entity_Destroy(uint64_t entityId) {
    const auto& ctx = ScriptEngine::GetContext();
    if (!ctx.activeScene || entityId == 0) return;
    scene::Entity entity = ctx.activeScene->FindEntityByUUID(core::UUID(entityId));
    if (entity.IsValid()) {
        ctx.activeScene->DestroyEntity(entity);
    }
}

void Akira_Audio_PlayEffect(int effectIndex) {
    if (effectIndex < 0 || effectIndex > static_cast<int>(audio::SoundEffect::LevelWin)) return;
    audio::AudioEngine::PlayEffect(static_cast<audio::SoundEffect>(effectIndex));
}

bool Akira_Input_IsKeyDown(int keyCode) {
    const auto& ctx = ScriptEngine::GetContext();
    if (!ctx.activeWindow || keyCode <= 0) return false;
    return ctx.activeWindow->IsKeyDown(static_cast<platform::KeyCode>(keyCode));
}

void Akira_Log(int level, const char* message) {
    if (!message) return;
    if (level == 1) {
        core::Logger::Warn("[Script] {}", message);
    } else if (level >= 2) {
        core::Logger::Error("[Script] {}", message);
    } else {
        core::Logger::Info("[Script] {}", message);
    }
}

} // extern "C"

void ScriptEngine::Initialize(scene::Scene* scene, const platform::Window* window) {
    s_context.activeScene = scene;
    s_context.activeWindow = window;
    core::Logger::Info("ScriptEngine initialized with native C-ABI binding table");
}

void ScriptEngine::Shutdown() {
    s_instances.clear();
    s_context.activeScene = nullptr;
    s_context.activeWindow = nullptr;
    core::Logger::Info("ScriptEngine shut down cleanly");
}

void ScriptEngine::RegisterScriptClass(std::string_view name, ScriptFactory factory) {
    s_factories[std::string(name)] = std::move(factory);
    core::Logger::Info("Registered script class: {}", name);
}

bool ScriptEngine::HasScriptClass(std::string_view name) {
    return s_factories.find(std::string(name)) != s_factories.end();
}

size_t ScriptEngine::GetActiveInstanceCount() {
    return s_instances.size();
}

void ScriptEngine::OnSceneStart(scene::Scene& scene) {
    s_instances.clear();

    for (auto& entity : scene.GetAllEntities()) {
        if (!entity.HasComponent<scene::ScriptComponent>()) continue;
        const auto& sc = entity.GetComponent<scene::ScriptComponent>();
        if (!sc.enabled) continue;

        auto it = s_factories.find(sc.className);
        if (it != s_factories.end()) {
            auto instance = it->second();
            instance->SetEntity(entity);
            instance->OnCreate();
            s_instances[entity.GetUUID()] = std::move(instance);
        } else {
            core::Logger::Warn("Script class '{}' referenced by entity '{}' not registered",
                               sc.className, entity.GetTag());
        }
    }
}

void ScriptEngine::OnSceneUpdate(scene::Scene& scene, float deltaTime) {
    std::vector<core::UUID> ids;
    ids.reserve(s_instances.size());
    for (const auto& [id, _] : s_instances) {
        ids.push_back(id);
    }

    for (const auto& id : ids) {
        auto it = s_instances.find(id);
        if (it == s_instances.end() || !it->second) continue;

        if (!scene.FindEntityByUUID(id).IsValid()) {
            it->second->OnDestroy();
            s_instances.erase(it);
            continue;
        }
        it->second->OnUpdate(deltaTime);
    }
}

void ScriptEngine::OnSceneStop(scene::Scene& scene) {
    (void)scene;
    for (auto& [id, instance] : s_instances) {
        if (instance) {
            instance->OnDestroy();
        }
    }
    s_instances.clear();
}

} // namespace akira::scripting

