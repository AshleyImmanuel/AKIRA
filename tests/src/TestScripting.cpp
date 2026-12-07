#include "akira/scripting/ScriptEngine.hpp"
#include "akira/scene/Scene.hpp"
#include "akira/core/Log.hpp"
#include <cmath>
#include <cstdlib>
#include <memory>

using namespace akira;

static void Expect(bool condition, const char* msg) {
    if (!condition) {
        core::Logger::Error("Scripting Test Assertion Failed: {}", msg);
        std::exit(1);
    }
}

class TestMoverScript : public scripting::ScriptInstance {
public:
    static inline int s_createCount = 0;
    static inline int s_updateCount = 0;
    static inline int s_destroyCount = 0;

    void OnCreate() override {
        ++s_createCount;
        uint64_t id = static_cast<uint64_t>(GetEntity().GetUUID());
        scripting::Akira_Entity_SetPosition(id, 10.0f, 20.0f);
    }

    void OnUpdate(float deltaTime) override {
        ++s_updateCount;
        uint64_t id = static_cast<uint64_t>(GetEntity().GetUUID());
        float px = 0.0f, py = 0.0f;
        scripting::Akira_Entity_GetPosition(id, &px, &py);
        scripting::Akira_Entity_SetPosition(id, px + 100.0f * deltaTime, py);
        scripting::Akira_Entity_SetVelocity(id, 100.0f, -25.0f);
    }

    void OnDestroy() override {
        ++s_destroyCount;
    }
};

int main() {
    core::Logger::Info("Running AkiraScripting Unit Tests...");

    scene::Scene scene;
    scripting::ScriptEngine::Initialize(&scene, nullptr);

    scripting::ScriptEngine::RegisterScriptClass("TestMoverScript", []() {
        return std::make_unique<TestMoverScript>();
    });
    Expect(scripting::ScriptEngine::HasScriptClass("TestMoverScript"), "Script class should be registered");

    scene::Entity mover = scene.CreateEntity("Mover");
    mover.AddComponent<scene::Rigidbody2DComponent>(scene::RigidbodyType::Dynamic);
    mover.AddComponent<scene::ScriptComponent>("TestMoverScript");

    scene::Entity disabled = scene.CreateEntity("DisabledMover");
    auto& dsc = disabled.AddComponent<scene::ScriptComponent>("TestMoverScript");
    dsc.enabled = false;

    scripting::ScriptEngine::OnSceneStart(scene);
    Expect(TestMoverScript::s_createCount == 1, "Only enabled script instance should run OnCreate");
    Expect(scripting::ScriptEngine::GetActiveInstanceCount() == 1, "Active instance count should be 1");

    const auto& posAfterCreate = mover.GetComponent<scene::TransformComponent>().position;
    Expect(std::abs(posAfterCreate.x - 10.0f) < 0.01f && std::abs(posAfterCreate.y - 20.0f) < 0.01f,
           "Akira_Entity_SetPosition should update TransformComponent");

    scripting::ScriptEngine::OnSceneUpdate(scene, 0.5f);
    Expect(TestMoverScript::s_updateCount == 1, "OnUpdate should execute once");

    float gx = 0.0f, gy = 0.0f;
    scripting::Akira_Entity_GetPosition(static_cast<uint64_t>(mover.GetUUID()), &gx, &gy);
    Expect(std::abs(gx - 60.0f) < 0.01f && std::abs(gy - 20.0f) < 0.01f,
           "Akira_Entity_GetPosition and SetPosition should advance x to 60");

    float vx = 0.0f, vy = 0.0f;
    scripting::Akira_Entity_GetVelocity(static_cast<uint64_t>(mover.GetUUID()), &vx, &vy);
    Expect(std::abs(vx - 100.0f) < 0.01f && std::abs(vy + 25.0f) < 0.01f,
           "Akira_Entity_GetVelocity and SetVelocity should update linearVelocity");

    uint64_t moverId = static_cast<uint64_t>(mover.GetUUID());
    scripting::Akira_Entity_SetRotation(moverId, 33.5f);
    Expect(std::abs(scripting::Akira_Entity_GetRotation(moverId) - 33.5f) < 0.01f,
           "Akira_Entity_SetRotation/GetRotation should round-trip angle");

    Expect(scripting::Akira_Entity_FindByTag("Mover") == moverId,
           "Akira_Entity_FindByTag should find Mover entity");
    Expect(scripting::Akira_Entity_FindByTag("MissingTag") == 0,
           "Akira_Entity_FindByTag should return 0 for missing tag");

    scripting::Akira_Audio_PlayEffect(0);

    scene::Entity tempTarget = scene.CreateEntity("TempTarget");
    uint64_t tempId = static_cast<uint64_t>(tempTarget.GetUUID());
    scripting::Akira_Entity_Destroy(tempId);
    Expect(!scene.FindEntityByUUID(core::UUID(tempId)).IsValid(),
           "Akira_Entity_Destroy should remove target entity from scene");

    Expect(!scripting::Akira_Input_IsKeyDown(static_cast<int>(platform::KeyCode::Space)),
           "Akira_Input_IsKeyDown should safely return false with null window");

    scripting::ScriptEngine::OnSceneStop(scene);
    Expect(TestMoverScript::s_destroyCount == 1, "OnDestroy should execute on stop");
    Expect(scripting::ScriptEngine::GetActiveInstanceCount() == 0, "Instances should clear on stop");

    scripting::ScriptEngine::Shutdown();
    core::Logger::Info("All AkiraScripting unit tests PASSED.");
    return 0;
}
