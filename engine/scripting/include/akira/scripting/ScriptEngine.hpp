#pragma once

#include "akira/core/UUID.hpp"
#include "akira/scene/Scene.hpp"
#include "akira/platform/Input.hpp"
#include "akira/platform/Window.hpp"

#include <string>
#include <string_view>
#include <unordered_map>
#include <functional>
#include <memory>

namespace akira::scripting {

// Native C-ABI structure for C# and native interop
extern "C" {
    struct AkiraScriptContext {
        scene::Scene* activeScene;
        const platform::Window* activeWindow;
    };

    void Akira_Entity_GetPosition(uint64_t entityId, float* outX, float* outY);
    void Akira_Entity_SetPosition(uint64_t entityId, float x, float y);
    float Akira_Entity_GetRotation(uint64_t entityId);
    void Akira_Entity_SetRotation(uint64_t entityId, float degrees);
    void Akira_Entity_GetVelocity(uint64_t entityId, float* outVx, float* outVy);
    void Akira_Entity_SetVelocity(uint64_t entityId, float vx, float vy);
    uint64_t Akira_Entity_FindByTag(const char* tag);
    void Akira_Entity_Destroy(uint64_t entityId);
    void Akira_Audio_PlayEffect(int effectIndex);
    bool Akira_Input_IsKeyDown(int keyCode);
    void Akira_Log(int level, const char* message);
}

class ScriptInstance {
public:
    virtual ~ScriptInstance() = default;
    virtual void OnCreate() {}
    virtual void OnUpdate(float /*deltaTime*/) {}
    virtual void OnDestroy() {}

    void SetEntity(scene::Entity entity) { m_entity = entity; }
    [[nodiscard]] scene::Entity GetEntity() const { return m_entity; }

protected:
    scene::Entity m_entity;
};

using ScriptFactory = std::function<std::unique_ptr<ScriptInstance>()>;

class ScriptEngine {
public:
    static void Initialize(scene::Scene* scene, const platform::Window* window);
    static void Shutdown();

    static void RegisterScriptClass(std::string_view name, ScriptFactory factory);

    static void OnSceneStart(scene::Scene& scene);
    static void OnSceneUpdate(scene::Scene& scene, float deltaTime);
    static void OnSceneStop(scene::Scene& scene);

    [[nodiscard]] static bool HasScriptClass(std::string_view name);
    [[nodiscard]] static size_t GetActiveInstanceCount();
    [[nodiscard]] static const AkiraScriptContext& GetContext() { return s_context; }

private:
    static inline AkiraScriptContext s_context{nullptr, nullptr};
    static inline std::unordered_map<std::string, ScriptFactory> s_factories;
    static inline std::unordered_map<core::UUID, std::unique_ptr<ScriptInstance>> s_instances;
};

} // namespace akira::scripting
