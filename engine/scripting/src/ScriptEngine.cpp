#include "akira/scripting/ScriptEngine.hpp"
#include "akira/core/Log.hpp"
#include "akira/platform/Window.hpp"

namespace akira::scripting {

extern "C" {

void Akira_Entity_GetPosition(uint64_t entityId, float* outX, float* outY) {
    if (!ScriptEngine::HasScriptClass("") && outX && outY) {
        *outX = 0.0f;
        *outY = 0.0f;
    }
}

void Akira_Entity_SetPosition(uint64_t entityId, float x, float y) {
}

void Akira_Entity_SetVelocity(uint64_t entityId, float vx, float vy) {
}

bool Akira_Input_IsKeyDown(int keyCode) {
    return false;
}

void Akira_Log(int level, const char* message) {
    if (message) {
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
    for (auto& [id, instance] : s_instances) {
        if (instance) {
            instance->OnUpdate(deltaTime);
        }
    }
}

void ScriptEngine::OnSceneStop(scene::Scene& scene) {
    for (auto& [id, instance] : s_instances) {
        if (instance) {
            instance->OnDestroy();
        }
    }
    s_instances.clear();
}

} // namespace akira::scripting

