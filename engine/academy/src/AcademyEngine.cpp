#include "akira/academy/AcademyEngine.hpp"
#include "akira/core/Log.hpp"
#include "akira/core/json.hpp"
#include "akira/scene/SceneSerializer.hpp"

#include <algorithm>
#include <cctype>
#include <fstream>

using json = nlohmann::ordered_json;

namespace akira::academy {

bool AcademyEngine::Initialize(std::filesystem::path storageDir) {
    m_storageDir = std::move(storageDir);
    BuildCurriculumManifest();
    LoadProgress();
    core::Logger::Info("AcademyEngine initialized with {} curriculum lessons", m_lessons.size());
    return true;
}

void AcademyEngine::BuildCurriculumManifest() {
    m_lessons.clear();
    m_conceptLookup.clear();

    m_lessons = {
        {0, "lesson_00_orientation", "Welcome and Orientation",
         "Learn what projects, scenes, entities, components, and assets mean in AKIRA.",
         LessonStatus::NotStarted,
         {{"getting_started.concepts", "Engine Concepts", "Core compositional architecture.", false, ""},
          {"getting_started.workspaces", "Editor Tour", "Dockable tool panels and navigation.", false, ""}}},

        {1, "lesson_01_first_project", "Your First Project",
         "Create the First Steps project from a guided template and configure window resolution.",
         LessonStatus::NotStarted,
         {{"project.structure", "Folder Structure", "Organizing assets, scripts, and scenes.", false, ""},
          {"project.settings", "Display Settings", "Window title, vsync, and resolution.", false, ""}}},

        {2, "lesson_02_art", "Make Your First Game Art",
         "Use Sprite Studio to create a player character and platform tiles using palettes.",
         LessonStatus::NotStarted,
         {{"sprite_studio.tools", "Pixel Tools", "Pencil, fill bucket, and eraser.", false, ""},
          {"sprite_studio.symmetry", "Symmetry Mode", "Drawing balanced character sprites.", false, ""}}},

        {3, "lesson_03_level", "Build a Level",
         "Place platforms, hazards, collectibles, and goal exit in the 2D scene.",
         LessonStatus::NotStarted,
         {{"scene.hierarchy", "Scene Hierarchy", "Entity ordering and positioning.", false, ""},
          {"scene.camera", "2D Camera", "Orthographic zoom and viewport bounds.", false, ""}}},

        {4, "lesson_04_movement", "Make the Player Move",
         "Introduce C# gameplay scripting, input actions, and kinematic velocity.",
         LessonStatus::NotStarted,
         {{"scripting.input_actions", "Input Mapping", "Handling WASD and Arrow key events.", false, ""},
          {"scripting.velocity", "Delta-Time Motion", "Framerate-independent movement logic.", false, ""}}},

        {5, "lesson_05_physics", "Add Collisions and Game Rules",
         "Configure rigidbodies, solid terrain colliders, hazard triggers, and item pickups.",
         LessonStatus::NotStarted,
         {{"physics.rigidbody", "Rigidbodies", "Static vs Dynamic simulation bodies.", false, ""},
          {"physics.triggers", "Collision Triggers", "Area detection for collectibles and hazards.", false, ""}}},

        {6, "lesson_06_audio_anim", "Add Animation and Sound",
         "Connect idle/run animation states and trigger procedural jump and collect sound effects.",
         LessonStatus::NotStarted,
         {{"animation.clips", "Sprite Clips", "Frame timing and looping state machines.", false, ""},
          {"audio.sound_effects", "Procedural SFX", "Synthesizing and playing sound effects.", false, ""}}},

        {7, "lesson_07_hud_rules", "Add the HUD and Finish Condition",
         "Track gold collectibles, display victory when exit is reached, and handle hazard respawns.",
         LessonStatus::NotStarted,
         {{"ui.hud", "Player HUD", "Displaying score and collectible counts.", false, ""},
          {"gameplay.win_condition", "Win State", "Triggering victory sequence and level reset.", false, ""}}},

        {8, "lesson_08_export", "Test, Debug and Export",
         "Inspect colliders using the debugger and package a standalone Windows executable.",
         LessonStatus::NotStarted,
         {{"debug.wireframes", "Collider Inspection", "Visualizing physics bounds in real time.", false, ""},
          {"export.windows_build", "Windows Exporter", "Compiling independent game binaries.", false, ""}}}
    };

    for (auto& lesson : m_lessons) {
        for (auto& cpt : lesson.concepts) {
            m_conceptLookup[cpt.id] = &cpt;
        }
    }
}

const Lesson* AcademyEngine::GetLesson(uint32_t index) const {
    return index < m_lessons.size() ? &m_lessons[index] : nullptr;
}

void AcademyEngine::SetLessonStatus(uint32_t index, LessonStatus status) {
    if (index < m_lessons.size()) {
        m_lessons[index].status = status;
        SaveProgress();
    }
}

void AcademyEngine::SetConceptBookmark(std::string_view conceptId, bool bookmarked) {
    auto it = m_conceptLookup.find(std::string(conceptId));
    if (it != m_conceptLookup.end()) {
        it->second->bookmarked = bookmarked;
        SaveProgress();
    }
}

void AcademyEngine::SetConceptNote(std::string_view conceptId, std::string_view note) {
    auto it = m_conceptLookup.find(std::string(conceptId));
    if (it != m_conceptLookup.end()) {
        it->second->userNote = note;
        SaveProgress();
    }
}

void AcademyEngine::ResetLearningProgress() {
    for (auto& lesson : m_lessons) {
        lesson.status = LessonStatus::NotStarted;
        for (auto& cpt : lesson.concepts) {
            cpt.bookmarked = false;
            cpt.userNote.clear();
        }
    }
    SaveProgress();
}

size_t AcademyEngine::GetCompletedLessonCount() const {
    return static_cast<size_t>(std::count_if(
        m_lessons.begin(), m_lessons.end(),
        [](const Lesson& lesson) { return lesson.status == LessonStatus::Completed; }));
}

std::vector<Concept> AcademyEngine::GetBookmarkedConcepts() const {
    std::vector<Concept> result;
    for (const auto& [id, ptr] : m_conceptLookup) {
        if (ptr && ptr->bookmarked) {
            result.push_back(*ptr);
        }
    }
    return result;
}

std::vector<Concept> AcademyEngine::SearchConcepts(std::string_view query) const {
    std::vector<Concept> result;
    if (query.empty()) return result;

    auto toLower = [](std::string_view sv) {
        std::string out(sv);
        std::transform(out.begin(), out.end(), out.begin(),
                       [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
        return out;
    };

    std::string needle = toLower(query);
    for (const auto& lesson : m_lessons) {
        for (const auto& cpt : lesson.concepts) {
            if (toLower(cpt.id).find(needle) != std::string::npos ||
                toLower(cpt.title).find(needle) != std::string::npos ||
                toLower(cpt.summary).find(needle) != std::string::npos ||
                toLower(cpt.userNote).find(needle) != std::string::npos) {
                result.push_back(cpt);
            }
        }
    }
    return result;
}

bool AcademyEngine::SaveProgress() {
    if (m_storageDir.empty()) return false;

    std::filesystem::create_directories(m_storageDir);
    auto filePath = m_storageDir / "academy_progress.json";

    json root;
    json lessonsJson = json::array();
    for (const auto& l : m_lessons) {
        json lJ;
        lJ["id"] = l.id;
        lJ["status"] = static_cast<int>(l.status);
        lessonsJson.push_back(lJ);
    }
    root["lessons"] = lessonsJson;

    json conceptsJson = json::array();
    for (const auto& [id, ptr] : m_conceptLookup) {
        if (ptr && (ptr->bookmarked || !ptr->userNote.empty())) {
            json cJ;
            cJ["id"] = id;
            cJ["bookmarked"] = ptr->bookmarked;
            cJ["note"] = ptr->userNote;
            conceptsJson.push_back(cJ);
        }
    }
    root["concepts"] = conceptsJson;

    std::ofstream file(filePath);
    if (!file.is_open()) return false;
    file << root.dump(4);
    return true;
}

bool AcademyEngine::LoadProgress() {
    auto filePath = m_storageDir / "academy_progress.json";
    if (!std::filesystem::exists(filePath)) return false;

    std::ifstream file(filePath);
    if (!file.is_open()) return false;

    try {
        json root = json::parse(file);
        if (root.contains("lessons") && root["lessons"].is_array()) {
            for (const auto& item : root["lessons"]) {
                std::string id = item.value("id", "");
                int status = item.value("status", 0);
                for (auto& l : m_lessons) {
                    if (l.id == id) {
                        l.status = static_cast<LessonStatus>(status);
                        break;
                    }
                }
            }
        }

        if (root.contains("concepts") && root["concepts"].is_array()) {
            for (const auto& item : root["concepts"]) {
                std::string id = item.value("id", "");
                auto it = m_conceptLookup.find(id);
                if (it != m_conceptLookup.end()) {
                    it->second->bookmarked = item.value("bookmarked", false);
                    it->second->userNote = item.value("note", "");
                }
            }
        }
        return true;
    } catch (...) {
        return false;
    }
}

bool AcademyEngine::GenerateFirstStepsCapstone(std::filesystem::path targetDir) {
    std::filesystem::create_directories(targetDir / "Scenes");
    std::filesystem::create_directories(targetDir / "Assets");
    std::filesystem::create_directories(targetDir / "Scripts");

    scene::Scene capstoneScene;

    // 1. Camera Entity
    scene::Entity camera = capstoneScene.CreateEntity("MainCamera");
    auto& cam = camera.AddComponent<scene::Camera2DComponent>();
    cam.zoom = 1.0f;
    cam.isPrimary = true;

    // 2. Player Entity
    scene::Entity player = capstoneScene.CreateEntity("Player");
    auto& pt = player.GetComponent<scene::TransformComponent>();
    pt.position = {0.0f, -60.0f};
    pt.scale = {48.0f, 48.0f};

    auto& pRb = player.AddComponent<scene::Rigidbody2DComponent>();
    pRb.type = scene::RigidbodyType::Dynamic;
    pRb.mass = 1.0f;
    pRb.gravityScale = 1.0f;

    auto& pBc = player.AddComponent<scene::BoxCollider2DComponent>();
    pBc.size = {48.0f, 48.0f};

    auto& pSr = player.AddComponent<scene::SpriteRendererComponent>();
    pSr.color = core::Color4::White();

    player.AddComponent<scene::ScriptComponent>("PlayerController");

    // 3. Ground Platform
    scene::Entity ground = capstoneScene.CreateEntity("Ground");
    auto& gt = ground.GetComponent<scene::TransformComponent>();
    gt.position = {0.0f, -140.0f};
    gt.scale = {960.0f, 60.0f};

    auto& gRb = ground.AddComponent<scene::Rigidbody2DComponent>();
    gRb.type = scene::RigidbodyType::Static;

    auto& gBc = ground.AddComponent<scene::BoxCollider2DComponent>();
    gBc.size = {960.0f, 60.0f};

    auto& gSr = ground.AddComponent<scene::SpriteRendererComponent>();
    gSr.color = core::Color4{0.2f, 0.5f, 0.3f, 1.0f};

    // 4. Floating Platform
    scene::Entity plat1 = capstoneScene.CreateEntity("Platform1");
    auto& p1t = plat1.GetComponent<scene::TransformComponent>();
    p1t.position = {-160.0f, -20.0f};
    p1t.scale = {140.0f, 20.0f};

    auto& p1Rb = plat1.AddComponent<scene::Rigidbody2DComponent>();
    p1Rb.type = scene::RigidbodyType::Static;

    auto& p1Bc = plat1.AddComponent<scene::BoxCollider2DComponent>();
    p1Bc.size = {140.0f, 20.0f};

    auto& p1Sr = plat1.AddComponent<scene::SpriteRendererComponent>();
    p1Sr.color = core::Color4{0.3f, 0.6f, 0.4f, 1.0f};

    // 5. Collectible Gem
    scene::Entity gem = capstoneScene.CreateEntity("CollectibleGem");
    auto& gemT = gem.GetComponent<scene::TransformComponent>();
    gemT.position = {-160.0f, 30.0f};
    gemT.scale = {24.0f, 24.0f};

    auto& gemBc = gem.AddComponent<scene::BoxCollider2DComponent>();
    gemBc.size = {24.0f, 24.0f};
    gemBc.isTrigger = true;

    auto& gemSr = gem.AddComponent<scene::SpriteRendererComponent>();
    gemSr.color = core::Color4{1.0f, 0.85f, 0.1f, 1.0f}; // Gold

    // 6. Hazard Spikes
    scene::Entity spikes = capstoneScene.CreateEntity("HazardSpikes");
    auto& spkT = spikes.GetComponent<scene::TransformComponent>();
    spkT.position = {120.0f, -100.0f};
    spkT.scale = {64.0f, 20.0f};

    auto& spkBc = spikes.AddComponent<scene::BoxCollider2DComponent>();
    spkBc.size = {64.0f, 20.0f};
    spkBc.isTrigger = true;

    auto& spkSr = spikes.AddComponent<scene::SpriteRendererComponent>();
    spkSr.color = core::Color4{0.9f, 0.2f, 0.2f, 1.0f}; // Crimson

    // 7. Goal Exit
    scene::Entity goal = capstoneScene.CreateEntity("GoalExit");
    auto& goalT = goal.GetComponent<scene::TransformComponent>();
    goalT.position = {360.0f, -70.0f};
    goalT.scale = {40.0f, 80.0f};

    auto& goalBc = goal.AddComponent<scene::BoxCollider2DComponent>();
    goalBc.size = {40.0f, 80.0f};
    goalBc.isTrigger = true;

    auto& goalSr = goal.AddComponent<scene::SpriteRendererComponent>();
    goalSr.color = core::Color4{0.2f, 0.6f, 1.0f, 1.0f}; // Blue portal

    scene::SceneSerializer serializer(&capstoneScene);
    serializer.Serialize((targetDir / "Scenes" / "FirstSteps.scene").generic_string());

    const auto projectPath = targetDir / "project.akira";
    if (!std::filesystem::exists(projectPath)) {
        json projectJson;
        projectJson["name"] = "FirstSteps";
        projectJson["version"] = "1.0.0";
        projectJson["engine_version"] = "0.1.0";
        projectJson["start_scene"] = "Scenes/FirstSteps.scene";
        projectJson["window"] = {
            {"width", 960},
            {"height", 540},
            {"title", "First Steps - AKIRA Platformer"},
            {"vsync", true}
        };

        std::ofstream projectFile(projectPath);
        if (!projectFile.is_open()) {
            core::Logger::Error("Failed to write capstone project manifest: {}", projectPath.string());
            return false;
        }
        projectFile << projectJson.dump(4) << "\n";
    }

    const auto scriptPath = targetDir / "Scripts" / "PlayerController.hpp";
    if (!std::filesystem::exists(scriptPath)) {
        std::ofstream scriptFile(scriptPath);
        if (!scriptFile.is_open()) {
            core::Logger::Error("Failed to write capstone starter script: {}", scriptPath.string());
            return false;
        }
        scriptFile << R"(#pragma once

#include "akira/scene/Entity.hpp"
#include "akira/scene/Components.hpp"
#include "akira/platform/Input.hpp"
#include "akira/audio/AudioEngine.hpp"
#include "akira/core/Log.hpp"

namespace akira::scripts {

class PlayerController {
public:
    static void Update(scene::Entity player, float dt, bool moveLeft, bool moveRight, bool jumpPressed) {
        if (!player.IsValid() || !player.HasComponent<scene::Rigidbody2DComponent>()) return;

        auto& rb = player.GetComponent<scene::Rigidbody2DComponent>();
        constexpr float moveSpeed = 220.0f;
        constexpr float jumpImpulse = 420.0f;

        if (moveLeft) {
            rb.linearVelocity.x = -moveSpeed;
        } else if (moveRight) {
            rb.linearVelocity.x = moveSpeed;
        } else {
            rb.linearVelocity.x *= 0.85f;
        }

        if (jumpPressed && std::abs(rb.linearVelocity.y) < 2.0f) {
            rb.linearVelocity.y = jumpImpulse;
            audio::AudioEngine::PlayEffect(audio::SoundEffect::Jump);
        }
    }
};

} // namespace akira::scripts
)";
    }

    core::Logger::Info("Generated First Steps platformer capstone project at: {}", targetDir.string());
    return true;
}

} // namespace akira::academy
