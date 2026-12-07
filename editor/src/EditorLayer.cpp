#include "akira/editor/EditorLayer.hpp"
#include "akira/core/Log.hpp"
#include "akira/core/Profiler.hpp"
#include "akira/core/ProjectExporter.hpp"
#include "akira/core/AssetManager.hpp"
#include "akira/scene/SceneSerializer.hpp"
#include "akira/scene/Prefab.hpp"
#include "akira/scripting/ScriptEngine.hpp"

#include "imgui.h"
#include "backends/imgui_impl_win32.h"
#include "backends/imgui_impl_opengl3.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <fstream>
#include <iomanip>
#include <sstream>

namespace akira::editor {

// ─── Static log buffer ──────────────────────────────────────────────────────
std::deque<LogEntry> EditorLayer::s_logBuffer;

void EditorLayer::PushLog(const std::string& msg, int level) {
    std::time_t now = std::time(nullptr);
    std::tm tmNow{};
#if defined(_WIN32)
    localtime_s(&tmNow, &now);
#else
    localtime_r(&now, &tmNow);
#endif
    char timeStr[16]{};
    std::strftime(timeStr, sizeof(timeStr), "%H:%M:%S", &tmNow);

    s_logBuffer.push_back({msg, level, std::string(timeStr)});
    if (s_logBuffer.size() > 512) s_logBuffer.pop_front();
}

// ─── Vector2 Colored Axis Dragger Helper ────────────────────────────────────
// Renders Blender / Godot style colored X (red) and Y (green) drag boxes
static bool DrawVec2Control(const char* label, core::Vec2& values, float resetValue = 0.0f, float speed = 1.0f) {
    bool changed = false;
    ImGui::PushID(label);

    ImGui::Columns(2, nullptr, false);
    ImGui::SetColumnWidth(0, 75.0f);
    ImGui::Text("%s", label);
    ImGui::NextColumn();

    float availW = ImGui::GetContentRegionAvail().x;
    float badgeW = 20.0f;
    float spacing = 6.0f;
    float itemW = std::max(40.0f, (availW - 2.0f * badgeW - spacing) * 0.5f);

    // X Axis Badge & Input
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.80f, 0.20f, 0.20f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.92f, 0.28f, 0.28f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.70f, 0.16f, 0.16f, 1.0f));
    if (ImGui::Button("X", ImVec2(badgeW, 22.0f))) {
        values.x = resetValue;
        changed = true;
    }
    ImGui::PopStyleColor(3);

    ImGui::SameLine(0.0f, 2.0f);
    ImGui::SetNextItemWidth(itemW);
    if (ImGui::DragFloat("##X", &values.x, speed, 0.0f, 0.0f, "%.1f")) {
        changed = true;
    }

    ImGui::SameLine(0.0f, spacing);

    // Y Axis Badge & Input
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.18f, 0.65f, 0.28f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.24f, 0.78f, 0.35f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.14f, 0.55f, 0.22f, 1.0f));
    if (ImGui::Button("Y", ImVec2(badgeW, 22.0f))) {
        values.y = resetValue;
        changed = true;
    }
    ImGui::PopStyleColor(3);

    ImGui::SameLine(0.0f, 2.0f);
    ImGui::SetNextItemWidth(itemW);
    if (ImGui::DragFloat("##Y", &values.y, speed, 0.0f, 0.0f, "%.1f")) {
        changed = true;
    }

    ImGui::Columns(1);
    ImGui::PopID();
    return changed;
}

// ─── Lifecycle ───────────────────────────────────────────────────────────────

EditorLayer::~EditorLayer() {
    Shutdown();
}

void EditorLayer::SetupAkiraTheme() {
    ImGuiStyle& style = ImGui::GetStyle();

    // Rounding & Spacing (Godot 4 desktop IDE proportions)
    style.WindowRounding    = 0.0f;  // Clean flat dock windows
    style.ChildRounding     = 3.0f;
    style.FrameRounding     = 3.0f;  // Subtle rounded inputs
    style.PopupRounding     = 4.0f;
    style.ScrollbarRounding = 4.0f;
    style.GrabRounding      = 3.0f;
    style.TabRounding       = 4.0f;

    style.WindowBorderSize  = 1.0f;
    style.ChildBorderSize   = 1.0f;
    style.FrameBorderSize   = 0.0f;
    style.PopupBorderSize   = 1.0f;
    style.TabBorderSize     = 0.0f;

    style.WindowPadding     = ImVec2(8, 8);
    style.FramePadding      = ImVec2(8, 4);
    style.ItemSpacing       = ImVec2(8, 6);
    style.ItemInnerSpacing  = ImVec2(6, 4);
    style.IndentSpacing     = 18.0f;
    style.ScrollbarSize     = 13.0f;
    style.GrabMinSize       = 10.0f;

    // ── Godot 4 Dark Theme Color Palette ──
    ImVec4* c = style.Colors;

    // Windows & Panels
    c[ImGuiCol_WindowBg]              = ImVec4(0.125f, 0.137f, 0.165f, 1.00f); // #20232a
    c[ImGuiCol_ChildBg]               = ImVec4(0.110f, 0.122f, 0.149f, 1.00f); // #1c1f26
    c[ImGuiCol_PopupBg]               = ImVec4(0.137f, 0.149f, 0.180f, 0.98f);

    // Borders
    c[ImGuiCol_Border]                = ImVec4(0.086f, 0.094f, 0.114f, 1.00f); // #16181d
    c[ImGuiCol_BorderShadow]          = ImVec4(0.000f, 0.000f, 0.000f, 0.00f);

    // Text
    c[ImGuiCol_Text]                  = ImVec4(0.871f, 0.890f, 0.918f, 1.00f); // #dee3ea
    c[ImGuiCol_TextDisabled]          = ImVec4(0.502f, 0.533f, 0.584f, 1.00f); // #808895

    // Frame backgrounds (Inputs, checkboxes, combos)
    c[ImGuiCol_FrameBg]               = ImVec4(0.086f, 0.094f, 0.114f, 1.00f); // #16181d
    c[ImGuiCol_FrameBgHovered]        = ImVec4(0.165f, 0.180f, 0.220f, 1.00f);
    c[ImGuiCol_FrameBgActive]         = ImVec4(0.200f, 0.220f, 0.271f, 1.00f);

    // Title & Menu bars
    c[ImGuiCol_TitleBg]               = ImVec4(0.098f, 0.106f, 0.129f, 1.00f);
    c[ImGuiCol_TitleBgActive]         = ImVec4(0.118f, 0.129f, 0.157f, 1.00f);
    c[ImGuiCol_TitleBgCollapsed]      = ImVec4(0.098f, 0.106f, 0.129f, 0.75f);
    c[ImGuiCol_MenuBarBg]             = ImVec4(0.098f, 0.106f, 0.129f, 1.00f);

    // Scrollbars
    c[ImGuiCol_ScrollbarBg]           = ImVec4(0.086f, 0.094f, 0.114f, 0.60f);
    c[ImGuiCol_ScrollbarGrab]         = ImVec4(0.200f, 0.220f, 0.271f, 1.00f);
    c[ImGuiCol_ScrollbarGrabHovered]  = ImVec4(0.278f, 0.549f, 0.749f, 1.00f);
    c[ImGuiCol_ScrollbarGrabActive]   = ImVec4(0.353f, 0.667f, 0.886f, 1.00f);

    // Godot Accent Blue (#478cbf)
    c[ImGuiCol_CheckMark]             = ImVec4(0.278f, 0.549f, 0.749f, 1.00f);
    c[ImGuiCol_SliderGrab]            = ImVec4(0.278f, 0.549f, 0.749f, 1.00f);
    c[ImGuiCol_SliderGrabActive]      = ImVec4(0.353f, 0.667f, 0.886f, 1.00f);

    // Buttons
    c[ImGuiCol_Button]                = ImVec4(0.165f, 0.180f, 0.220f, 1.00f); // #2a2e38
    c[ImGuiCol_ButtonHovered]         = ImVec4(0.220f, 0.243f, 0.298f, 1.00f);
    c[ImGuiCol_ButtonActive]          = ImVec4(0.278f, 0.549f, 0.749f, 1.00f);

    // Tree headers & Selectables
    c[ImGuiCol_Header]                = ImVec4(0.165f, 0.180f, 0.220f, 1.00f);
    c[ImGuiCol_HeaderHovered]         = ImVec4(0.200f, 0.353f, 0.518f, 1.00f);
    c[ImGuiCol_HeaderActive]          = ImVec4(0.278f, 0.549f, 0.749f, 1.00f);

    // Tabs
    c[ImGuiCol_Tab]                   = ImVec4(0.110f, 0.122f, 0.149f, 1.00f);
    c[ImGuiCol_TabHovered]            = ImVec4(0.220f, 0.400f, 0.588f, 1.00f);
    c[ImGuiCol_TabSelected]           = ImVec4(0.165f, 0.298f, 0.451f, 1.00f);
    c[ImGuiCol_TabSelectedOverline]   = ImVec4(0.278f, 0.549f, 0.749f, 1.00f);
    c[ImGuiCol_TabDimmed]             = ImVec4(0.098f, 0.106f, 0.129f, 1.00f);
    c[ImGuiCol_TabDimmedSelected]     = ImVec4(0.137f, 0.235f, 0.353f, 1.00f);

    // Separators
    c[ImGuiCol_Separator]             = ImVec4(0.086f, 0.094f, 0.114f, 1.00f);
    c[ImGuiCol_SeparatorHovered]      = ImVec4(0.278f, 0.549f, 0.749f, 0.80f);
    c[ImGuiCol_SeparatorActive]       = ImVec4(0.278f, 0.549f, 0.749f, 1.00f);
}

bool EditorLayer::Initialize(HWND hwnd) {
    if (m_initialized) return true;

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;

    // Load High-Quality Windows Vector Fonts for Commercial IDE Appearance
    ImFontConfig fontCfg;
    fontCfg.OversampleH = 2;
    fontCfg.OversampleV = 2;
    fontCfg.PixelSnapH = true;

    if (std::filesystem::exists("C:/Windows/Fonts/segoeui.ttf")) {
        m_fontRegular = io.Fonts->AddFontFromFileTTF("C:/Windows/Fonts/segoeui.ttf", 15.0f, &fontCfg);
    }
    if (std::filesystem::exists("C:/Windows/Fonts/segoeuib.ttf")) {
        m_fontBold = io.Fonts->AddFontFromFileTTF("C:/Windows/Fonts/segoeuib.ttf", 15.0f, &fontCfg);
    }
    if (std::filesystem::exists("C:/Windows/Fonts/consola.ttf")) {
        m_fontCode = io.Fonts->AddFontFromFileTTF("C:/Windows/Fonts/consola.ttf", 13.5f, &fontCfg);
    }
    if (!m_fontRegular) {
        m_fontRegular = io.Fonts->AddFontDefault();
    }

    SetupAkiraTheme();

    if (!ImGui_ImplWin32_Init(hwnd)) {
        core::Logger::Error("Failed to initialize ImGui Win32 backend");
        return false;
    }

    if (!ImGui_ImplOpenGL3_Init("#version 330")) {
        core::Logger::Error("Failed to initialize ImGui OpenGL3 backend");
        ImGui_ImplWin32_Shutdown();
        return false;
    }

    // Initialize Procedural Character Texture for Authentic Game Visuals
    m_heroTexture = rhi::Texture2D::CreateProceduralCharacter();

    m_academy.Initialize("academy_editor");
    RefreshProjectFiles();
    if (std::filesystem::exists(m_projectRoot / "Scripts/PlayerController.hpp")) {
        OpenFileInScriptWorkspace(m_projectRoot / "Scripts/PlayerController.hpp");
    }

    PushLog("AKIRA Editor initialized successfully", 0);
    PushLog("OpenGL 3.3 Core | C++20 | Win32 Native Desktop Environment", 0);
    PushLog("Project workspace: projects/FirstSteps (Ready)", 0);

    m_initialized = true;
    core::Logger::Info("AkiraEditor UI Layer initialized successfully");
    return true;
}

void EditorLayer::Shutdown() {
    if (m_initialized) {
        m_heroTexture.Destroy();
        ImGui_ImplOpenGL3_Shutdown();
        ImGui_ImplWin32_Shutdown();
        ImGui::DestroyContext();
        m_initialized = false;
        core::Logger::Info("AkiraEditor UI Layer shut down cleanly");
    }
}

void EditorLayer::BeginFrame() {
    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplWin32_NewFrame();
    ImGui::NewFrame();
}

void EditorLayer::EndFrame() {
    ImGui::Render();
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
}

// ─── Undo / Redo, Play Mode, & Project File Helpers ─────────────────────────

void EditorLayer::PushUndoSnapshot(scene::Scene& activeScene) {
    scene::SceneSerializer ser(&activeScene);
    std::string snap = ser.SerializeToString();
    if (!m_undoStack.empty() && m_undoStack.back() == snap) return;
    m_undoStack.push_back(std::move(snap));
    if (m_undoStack.size() > 64) {
        m_undoStack.erase(m_undoStack.begin());
    }
    m_redoStack.clear();
}

void EditorLayer::Undo(scene::Scene& activeScene) {
    if (m_undoStack.empty() || IsPlayMode()) return;
    scene::SceneSerializer ser(&activeScene);
    m_redoStack.push_back(ser.SerializeToString());

    std::string prev = std::move(m_undoStack.back());
    m_undoStack.pop_back();
    activeScene = scene::Scene();
    scene::SceneSerializer deser(&activeScene);
    deser.DeserializeFromString(prev);
    m_selectedEntity = scene::Entity();
    PushLog("Undo applied", 0);
}

void EditorLayer::Redo(scene::Scene& activeScene) {
    if (m_redoStack.empty() || IsPlayMode()) return;
    scene::SceneSerializer ser(&activeScene);
    m_undoStack.push_back(ser.SerializeToString());

    std::string next = std::move(m_redoStack.back());
    m_redoStack.pop_back();
    activeScene = scene::Scene();
    scene::SceneSerializer deser(&activeScene);
    deser.DeserializeFromString(next);
    m_selectedEntity = scene::Entity();
    PushLog("Redo applied", 0);
}

void EditorLayer::StartPlayMode(scene::Scene& activeScene) {
    if (m_simState != SimulationState::Edit) return;
    scene::SceneSerializer ser(&activeScene);
    m_sceneSnapshot = ser.SerializeToString();
    m_simState = SimulationState::Play;
    scripting::ScriptEngine::OnSceneStart(activeScene);
    PushLog("Simulation started (Play Mode)", 0);
}

void EditorLayer::StopPlayMode(scene::Scene& activeScene) {
    if (m_simState == SimulationState::Edit) return;
    scripting::ScriptEngine::OnSceneStop(activeScene);
    m_simState = SimulationState::Edit;
    if (!m_sceneSnapshot.empty()) {
        activeScene = scene::Scene();
        scene::SceneSerializer deser(&activeScene);
        deser.DeserializeFromString(m_sceneSnapshot);
        m_selectedEntity = scene::Entity();
    }
    PushLog("Simulation stopped, active scene restored", 0);
}

void EditorLayer::SaveActiveScene(scene::Scene& activeScene) {
    core::AssetManager::EnsureProjectRootWorkingDir();
    scene::SceneSerializer ser(&activeScene);
    if (ser.Serialize(m_activeScenePath.string())) {
        PushLog("Saved scene to " + m_activeScenePath.string(), 0);
        RefreshProjectFiles();
    } else {
        PushLog("Failed to save scene to " + m_activeScenePath.string(), 2);
    }
}

void EditorLayer::LoadSceneFromPath(scene::Scene& activeScene, const std::filesystem::path& scenePath) {
    core::AssetManager::EnsureProjectRootWorkingDir();
    if (!std::filesystem::exists(scenePath)) {
        PushLog("Scene file not found: " + scenePath.string(), 2);
        return;
    }
    PushUndoSnapshot(activeScene);
    activeScene = scene::Scene();
    scene::SceneSerializer ser(&activeScene);
    if (ser.Deserialize(scenePath.string())) {
        m_activeScenePath = scenePath;
        m_selectedEntity = scene::Entity();
        ResetCamera();
        PushLog("Loaded scene: " + scenePath.string(), 0);
    } else {
        PushLog("Failed to load scene: " + scenePath.string(), 2);
    }
}

void EditorLayer::RefreshProjectFiles() {
    core::AssetManager::EnsureProjectRootWorkingDir();
    m_projectFiles.clear();
    if (!std::filesystem::exists(m_projectRoot)) return;

    std::error_code ec;
    for (const auto& entry : std::filesystem::recursive_directory_iterator(m_projectRoot, ec)) {
        if (!entry.is_regular_file()) continue;
        ProjectFileEntry item;
        item.fullPath = entry.path();
        item.relativePath = std::filesystem::relative(entry.path(), m_projectRoot, ec).generic_string();
        item.filename = entry.path().filename().string();
        item.extension = entry.path().extension().string();
        m_projectFiles.push_back(std::move(item));
    }
    std::sort(m_projectFiles.begin(), m_projectFiles.end(),
              [](const ProjectFileEntry& a, const ProjectFileEntry& b) {
                  return a.relativePath < b.relativePath;
              });
}

void EditorLayer::OpenFileInScriptWorkspace(const std::filesystem::path& filePath) {
    std::ifstream f(filePath, std::ios::binary);
    if (!f.is_open()) {
        PushLog("Unable to open file: " + filePath.string(), 2);
        return;
    }
    std::stringstream ss;
    ss << f.rdbuf();
    m_openScriptPath = filePath;
    m_scriptEditBuffer = ss.str();
    m_scriptDirty = false;
}

// ─── Camera & Viewport Navigation ────────────────────────────────────────────

core::Mat4 EditorLayer::GetCameraProjection(uint32_t viewportWidth, uint32_t viewportHeight) const {
    float halfW = (static_cast<float>(viewportWidth) * 0.5f) / m_cameraZoom;
    float halfH = (static_cast<float>(viewportHeight) * 0.5f) / m_cameraZoom;
    return core::Mat4::Orthographic(
        -halfW + m_cameraPosition.x,  halfW + m_cameraPosition.x,
        -halfH + m_cameraPosition.y,  halfH + m_cameraPosition.y,
        -1.0f, 1.0f
    );
}

void EditorLayer::HandleInput(scene::Scene& activeScene, uint32_t vw, uint32_t vh) {
    ImGuiIO& io = ImGui::GetIO();

    float vpX = m_leftPanelWidth;
    float vpY = GetTopOffset() + GetViewportToolstripHeight();
    float localMouseX = io.MousePos.x - vpX;
    float localMouseY = io.MousePos.y - vpY;

    bool mouseInViewport = (localMouseX >= 0.0f && localMouseX <= static_cast<float>(vw) &&
                            localMouseY >= 0.0f && localMouseY <= static_cast<float>(vh));

    // Track cursor coordinates in game world space
    if (mouseInViewport) {
        float halfW = (static_cast<float>(vw) * 0.5f) / m_cameraZoom;
        float halfH = (static_cast<float>(vh) * 0.5f) / m_cameraZoom;
        float nx = (localMouseX / static_cast<float>(vw)) * 2.0f - 1.0f;
        float ny = 1.0f - (localMouseY / static_cast<float>(vh)) * 2.0f;
        m_cursorWorldX = m_cameraPosition.x + nx * halfW;
        m_cursorWorldY = m_cameraPosition.y + ny * halfH;
    }

    // Camera Zoom with Mouse Wheel
    if (!io.WantCaptureMouse && mouseInViewport && io.MouseWheel != 0.0f) {
        float zoomDelta = io.MouseWheel * 0.15f * m_cameraZoom;
        m_cameraZoom = std::clamp(m_cameraZoom + zoomDelta, 0.15f, 8.0f);
    }

    // Camera Pan with Right Mouse or Middle Mouse
    if (mouseInViewport && (ImGui::IsMouseDragging(ImGuiMouseButton_Right) || ImGui::IsMouseDragging(ImGuiMouseButton_Middle))) {
        auto btn = ImGui::IsMouseDragging(ImGuiMouseButton_Right) ? ImGuiMouseButton_Right : ImGuiMouseButton_Middle;
        ImVec2 d = ImGui::GetMouseDragDelta(btn);
        m_cameraPosition.x -= d.x / m_cameraZoom;
        m_cameraPosition.y += d.y / m_cameraZoom;
        ImGui::ResetMouseDragDelta(btn);
    }

    // Entity Left-Click Selection & Viewport Gizmo Manipulation
    if (!io.WantCaptureMouse && mouseInViewport && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
        bool startedDrag = false;
        if (!IsPlayMode() && m_transformTool != TransformTool::Select &&
            m_selectedEntity.IsValid() && m_selectedEntity.HasComponent<scene::TransformComponent>()) {
            const auto& tc = m_selectedEntity.GetComponent<scene::TransformComponent>();
            core::Vec2 sz = tc.scale;
            if (m_selectedEntity.HasComponent<scene::BoxCollider2DComponent>())
                sz = m_selectedEntity.GetComponent<scene::BoxCollider2DComponent>().size;
            if (sz.x < 16.0f) sz.x = 16.0f;
            if (sz.y < 16.0f) sz.y = 16.0f;

            if (m_cursorWorldX >= tc.position.x - sz.x * 0.5f - 8.0f &&
                m_cursorWorldX <= tc.position.x + sz.x * 0.5f + 8.0f &&
                m_cursorWorldY >= tc.position.y - sz.y * 0.5f - 8.0f &&
                m_cursorWorldY <= tc.position.y + sz.y * 0.5f + 8.0f) {
                scene::SceneSerializer ser(&activeScene);
                m_dragPreSnapshot = ser.SerializeToString();
                m_dragStartWorld = {m_cursorWorldX, m_cursorWorldY};
                m_dragStartPos = tc.position;
                m_dragStartScale = tc.scale;
                m_dragStartRot = tc.rotation;
                m_isDraggingEntity = true;
                startedDrag = true;
            }
        }

        if (!startedDrag) {
            bool found = false;
            auto entities = activeScene.GetAllEntities();
            for (auto it = entities.rbegin(); it != entities.rend(); ++it) {
                if (it->HasComponent<scene::TransformComponent>()) {
                    const auto& tc = it->GetComponent<scene::TransformComponent>();
                    core::Vec2 sz = tc.scale;
                    if (it->HasComponent<scene::BoxCollider2DComponent>())
                        sz = it->GetComponent<scene::BoxCollider2DComponent>().size;
                    if (sz.x < 16.0f) sz.x = 16.0f;
                    if (sz.y < 16.0f) sz.y = 16.0f;

                    if (m_cursorWorldX >= tc.position.x - sz.x * 0.5f && m_cursorWorldX <= tc.position.x + sz.x * 0.5f &&
                        m_cursorWorldY >= tc.position.y - sz.y * 0.5f && m_cursorWorldY <= tc.position.y + sz.y * 0.5f) {
                        m_selectedEntity = *it;
                        found = true;
                        break;
                    }
                }
            }
            if (!found) m_selectedEntity = scene::Entity();
        }
    }

    if (m_isDraggingEntity && ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
        if (m_selectedEntity.IsValid() && m_selectedEntity.HasComponent<scene::TransformComponent>()) {
            auto& tc = m_selectedEntity.GetComponent<scene::TransformComponent>();
            float dx = m_cursorWorldX - m_dragStartWorld.x;
            float dy = m_cursorWorldY - m_dragStartWorld.y;

            if (m_transformTool == TransformTool::Move) {
                float nx = m_dragStartPos.x + dx;
                float ny = m_dragStartPos.y + dy;
                if (m_snapEnabled || io.KeyShift) {
                    nx = std::round(nx / m_snapStep) * m_snapStep;
                    ny = std::round(ny / m_snapStep) * m_snapStep;
                }
                tc.position = {nx, ny};
            } else if (m_transformTool == TransformTool::Scale) {
                float sx = std::max(4.0f, m_dragStartScale.x + dx * 2.0f);
                float sy = std::max(4.0f, m_dragStartScale.y + dy * 2.0f);
                if (m_snapEnabled || io.KeyShift) {
                    sx = std::max(4.0f, std::round(sx / m_snapStep) * m_snapStep);
                    sy = std::max(4.0f, std::round(sy / m_snapStep) * m_snapStep);
                }
                tc.scale = {sx, sy};
            } else if (m_transformTool == TransformTool::Rotate) {
                float rot = m_dragStartRot + dx * 0.5f;
                if (m_snapEnabled || io.KeyShift) {
                    rot = std::round(rot / 15.0f) * 15.0f;
                }
                tc.rotation = rot;
            }
        }
    }

    if (m_isDraggingEntity && ImGui::IsMouseReleased(ImGuiMouseButton_Left)) {
        m_isDraggingEntity = false;
        scene::SceneSerializer ser(&activeScene);
        if (ser.SerializeToString() != m_dragPreSnapshot) {
            m_undoStack.push_back(std::move(m_dragPreSnapshot));
            if (m_undoStack.size() > 64) m_undoStack.erase(m_undoStack.begin());
            m_redoStack.clear();
        }
        m_dragPreSnapshot.clear();
    }

    // Keyboard Shortcuts
    if (!io.WantCaptureKeyboard) {
        if (io.KeyCtrl) {
            if (ImGui::IsKeyPressed(ImGuiKey_Z)) Undo(activeScene);
            if (ImGui::IsKeyPressed(ImGuiKey_Y)) Redo(activeScene);
            if (ImGui::IsKeyPressed(ImGuiKey_S)) SaveActiveScene(activeScene);
            if (ImGui::IsKeyPressed(ImGuiKey_O)) LoadSceneFromPath(activeScene, m_activeScenePath);
            if (ImGui::IsKeyPressed(ImGuiKey_N) && !IsPlayMode()) {
                PushUndoSnapshot(activeScene);
                activeScene = scene::Scene();
                m_selectedEntity = scene::Entity();
                PushLog("Created new empty scene", 0);
            }
        } else if (m_currentWorkspace == WorkspaceMode::TwoD) {
            if (ImGui::IsKeyPressed(ImGuiKey_Q)) m_transformTool = TransformTool::Select;
            if (ImGui::IsKeyPressed(ImGuiKey_W)) m_transformTool = TransformTool::Move;
            if (ImGui::IsKeyPressed(ImGuiKey_E)) m_transformTool = TransformTool::Rotate;
            if (ImGui::IsKeyPressed(ImGuiKey_R)) m_transformTool = TransformTool::Scale;
            if (ImGui::IsKeyPressed(ImGuiKey_F) && m_selectedEntity.IsValid() && m_selectedEntity.HasComponent<scene::TransformComponent>()) {
                m_cameraPosition = m_selectedEntity.GetComponent<scene::TransformComponent>().position;
            }
            if (ImGui::IsKeyPressed(ImGuiKey_Delete) && m_selectedEntity.IsValid() && !IsPlayMode()) {
                PushUndoSnapshot(activeScene);
                activeScene.DestroyEntity(m_selectedEntity);
                m_selectedEntity = scene::Entity();
            }
        }
    }
}

// ─── Scene Backdrop & Viewport Framing ───────────────────────────────────────

void EditorLayer::RenderSceneBackdrop(renderer::SpriteRenderer& renderer, uint32_t /*vpW*/, uint32_t /*vpH*/) {
    // 1. Subtle Dark Sky / Stage inside the 960x540 game safe frame
    constexpr float gW = 960.0f;
    constexpr float gH = 540.0f;

    // Inside Camera Viewfinder Background: Soft dusk atmospheric tone
    renderer.DrawQuad({0.0f, 0.0f}, {gW, gH}, core::Color4{0.09f, 0.11f, 0.15f, 1.0f});

    // Distant mountain ridge backdrop inside camera frame
    renderer.DrawQuad({-240.0f, -80.0f}, {500.0f, 140.0f}, core::Color4{0.12f, 0.15f, 0.20f, 0.85f});
    renderer.DrawQuad({220.0f, -70.0f}, {480.0f, 160.0f}, core::Color4{0.14f, 0.17f, 0.22f, 0.85f});

    // Subtle star points in upper sky
    core::Color4 starCol{0.80f, 0.85f, 0.95f, 0.40f};
    renderer.DrawQuad({-380.0f, 180.0f}, {2.0f, 2.0f}, starCol);
    renderer.DrawQuad({-220.0f, 220.0f}, {2.5f, 2.5f}, starCol);
    renderer.DrawQuad({-80.0f, 160.0f}, {1.8f, 1.8f}, starCol);
    renderer.DrawQuad({110.0f, 210.0f}, {2.2f, 2.2f}, starCol);
    renderer.DrawQuad({290.0f, 175.0f}, {2.0f, 2.0f}, starCol);
    renderer.DrawQuad({420.0f, 230.0f}, {2.5f, 2.5f}, starCol);

    // 2. Translucent Letterbox/Pillarbox Shading outside 960x540
    // (Gives the authentic Godot / Unity camera viewfinder framing)
    core::Color4 outsideDim{0.04f, 0.05f, 0.07f, 0.65f};
    constexpr float margin = 3000.0f;

    // Top margin
    renderer.DrawQuad({0.0f, gH * 0.5f + margin * 0.5f}, {margin * 2.0f, margin}, outsideDim);
    // Bottom margin
    renderer.DrawQuad({0.0f, -gH * 0.5f - margin * 0.5f}, {margin * 2.0f, margin}, outsideDim);
    // Left margin
    renderer.DrawQuad({-gW * 0.5f - margin * 0.5f, 0.0f}, {margin, gH}, outsideDim);
    // Right margin
    renderer.DrawQuad({gW * 0.5f + margin * 0.5f, 0.0f}, {margin, gH}, outsideDim);
}

// ─── Scene Entities (Rich Visuals for Authentic Game Feel) ───────────────────

void EditorLayer::RenderSceneEntities(scene::Scene& activeScene, renderer::SpriteRenderer& renderer) {
    for (auto& entity : activeScene.GetAllEntities()) {
        if (!entity.HasComponent<scene::TransformComponent>()) continue;
        const auto& tc = entity.GetComponent<scene::TransformComponent>();
        const std::string& tag = entity.GetTag();

        // 1. HERO CHARACTER (Akira Protagonist Pixel Art Sprite)
        if (tag == "Player") {
            renderer.DrawSprite(tc.position, tc.scale, m_heroTexture, core::Color4::White());
            continue;
        }

        // 2. GROUND PLATFORM (Two-tone grass top with stone/dirt base)
        if (tag == "Ground") {
            // Main Earth/Stone foundation
            renderer.DrawQuad(tc.position, tc.scale, core::Color4{0.18f, 0.20f, 0.24f, 1.0f});
            // Lush Grass Layer along top edge (12px)
            float grassH = 12.0f;
            core::Vec2 grassPos{tc.position.x, tc.position.y + tc.scale.y * 0.5f - grassH * 0.5f};
            renderer.DrawQuad(grassPos, {tc.scale.x, grassH}, core::Color4{0.22f, 0.63f, 0.38f, 1.0f});
            // Highlight Grass Rim along very top (2.5px)
            float rimH = 2.5f;
            core::Vec2 rimPos{tc.position.x, tc.position.y + tc.scale.y * 0.5f - rimH * 0.5f};
            renderer.DrawQuad(rimPos, {tc.scale.x, rimH}, core::Color4{0.40f, 0.82f, 0.52f, 1.0f});
            continue;
        }

        // 3. FLOATING PLATFORM (Beveled wood/stone platform)
        if (tag.find("Platform") != std::string::npos) {
            // Main platform slab
            renderer.DrawQuad(tc.position, tc.scale, core::Color4{0.24f, 0.45f, 0.35f, 1.0f});
            // Top walkable strip
            float stripH = 5.0f;
            core::Vec2 stripPos{tc.position.x, tc.position.y + tc.scale.y * 0.5f - stripH * 0.5f};
            renderer.DrawQuad(stripPos, {tc.scale.x, stripH}, core::Color4{0.36f, 0.72f, 0.54f, 1.0f});
            // Bottom shadow edge
            core::Vec2 shadowPos{tc.position.x, tc.position.y - tc.scale.y * 0.5f + 1.5f};
            renderer.DrawQuad(shadowPos, {tc.scale.x, 3.0f}, core::Color4{0.14f, 0.28f, 0.20f, 1.0f});
            continue;
        }

        // 4. COLLECTIBLE GEM (Faceted Golden Diamond with Sparkle Core)
        if (tag == "Gem") {
            // Golden diamond body
            renderer.DrawQuad(tc.position, tc.scale, core::Color4{0.95f, 0.82f, 0.18f, 1.0f});
            // Inner sparkle facet
            core::Vec2 innerSz = {tc.scale.x * 0.5f, tc.scale.y * 0.5f};
            renderer.DrawQuad(tc.position, innerSz, core::Color4{1.0f, 0.98f, 0.65f, 1.0f});
            continue;
        }

        // 5. HAZARD SPIKES (4 Pointy Triangular Chevron Teeth)
        if (tag == "Spikes") {
            // Base warning plate
            float baseH = 4.0f;
            core::Vec2 basePos{tc.position.x, tc.position.y - tc.scale.y * 0.5f + baseH * 0.5f};
            renderer.DrawQuad(basePos, {tc.scale.x, baseH}, core::Color4{0.50f, 0.15f, 0.15f, 1.0f});

            // 4 Spike teeth
            int count = 4;
            float toothW = tc.scale.x / static_cast<float>(count);
            float toothH = tc.scale.y - baseH;
            float startX = tc.position.x - tc.scale.x * 0.5f + toothW * 0.5f;
            float toothY = tc.position.y - tc.scale.y * 0.5f + baseH + toothH * 0.5f;

            for (int i = 0; i < count; ++i) {
                float tx = startX + static_cast<float>(i) * toothW;
                // Outer spike tooth
                renderer.DrawQuad({tx, toothY}, {toothW * 0.80f, toothH}, core::Color4{0.85f, 0.22f, 0.22f, 1.0f});
                // Metallic center gleam
                renderer.DrawQuad({tx, toothY}, {toothW * 0.25f, toothH * 0.85f}, core::Color4{1.0f, 0.70f, 0.70f, 1.0f});
            }
            continue;
        }

        // 6. GOAL PORTAL (Gateway Arch with Energetic Cyan Core)
        if (tag == "Goal") {
            // Outer Arch Pillars
            float pillarW = 6.0f;
            core::Vec2 leftPillar{tc.position.x - tc.scale.x * 0.5f + pillarW * 0.5f, tc.position.y};
            core::Vec2 rightPillar{tc.position.x + tc.scale.x * 0.5f - pillarW * 0.5f, tc.position.y};
            renderer.DrawQuad(leftPillar, {pillarW, tc.scale.y}, core::Color4{0.18f, 0.40f, 0.65f, 1.0f});
            renderer.DrawQuad(rightPillar, {pillarW, tc.scale.y}, core::Color4{0.18f, 0.40f, 0.65f, 1.0f});

            // Top Lintel Arch
            core::Vec2 topLintel{tc.position.x, tc.position.y + tc.scale.y * 0.5f - 4.0f};
            renderer.DrawQuad(topLintel, {tc.scale.x, 8.0f}, core::Color4{0.25f, 0.55f, 0.85f, 1.0f});

            // Glowing Energetic Portal Core
            core::Vec2 coreSz{tc.scale.x - pillarW * 2.0f, tc.scale.y - 12.0f};
            renderer.DrawQuad(tc.position, coreSz, core::Color4{0.20f, 0.80f, 0.95f, 0.75f});
            renderer.DrawQuad(tc.position, {coreSz.x * 0.4f, coreSz.y * 0.7f}, core::Color4{0.80f, 0.95f, 1.0f, 0.90f});
            continue;
        }

        // 7. General SpriteRenderer Component (Fallback)
        if (entity.HasComponent<scene::SpriteRendererComponent>()) {
            const auto& sc = entity.GetComponent<scene::SpriteRendererComponent>();
            renderer.DrawQuad(tc.position, tc.scale, sc.color);
        }
    }
}

// ─── Scene Gizmos & Viewport Overlay ─────────────────────────────────────────

void EditorLayer::RenderSceneGizmos(scene::Scene& activeScene, renderer::SpriteRenderer& renderer) {
    if (m_showGrid) {
        // Minor Grid (every 32 units, subtle)
        for (float y = -1024.0f; y <= 1024.0f; y += 32.0f) {
            bool isMajor = (static_cast<int>(y) % 128 == 0);
            core::Color4 col = isMajor ? core::Color4{0.22f, 0.25f, 0.30f, 0.40f}
                                       : core::Color4{0.16f, 0.18f, 0.22f, 0.18f};
            renderer.DrawQuad({0.0f, y}, {4096.0f, isMajor ? 1.5f : 0.8f}, col);
        }
        for (float x = -1024.0f; x <= 1024.0f; x += 32.0f) {
            bool isMajor = (static_cast<int>(x) % 128 == 0);
            core::Color4 col = isMajor ? core::Color4{0.22f, 0.25f, 0.30f, 0.40f}
                                       : core::Color4{0.16f, 0.18f, 0.22f, 0.18f};
            renderer.DrawQuad({x, 0.0f}, {isMajor ? 1.5f : 0.8f, 4096.0f}, col);
        }

        // Origin Axes (X: Red, Y: Green)
        renderer.DrawQuad({0.0f, 0.0f}, {4096.0f, 1.8f}, core::Color4{0.75f, 0.25f, 0.25f, 0.70f});
        renderer.DrawQuad({0.0f, 0.0f}, {1.8f, 4096.0f}, core::Color4{0.25f, 0.75f, 0.35f, 0.70f});
    }

    if (m_showSafeFrame) {
        // ── Game Camera Resolution Safe Frame (960 x 540) ──
        // (Iconic Godot 4 / Unity 2D viewport project resolution boundary)
        constexpr float gW = 960.0f;
        constexpr float gH = 540.0f;
        core::Color4 frameCol{0.28f, 0.55f, 0.75f, 0.70f}; // Godot camera frame blue

        renderer.DrawQuad({0.0f, gH * 0.5f}, {gW, 1.5f}, frameCol);
        renderer.DrawQuad({0.0f, -gH * 0.5f}, {gW, 1.5f}, frameCol);
        renderer.DrawQuad({-gW * 0.5f, 0.0f}, {1.5f, gH}, frameCol);
        renderer.DrawQuad({gW * 0.5f, 0.0f}, {1.5f, gH}, frameCol);

        // Corner brackets (Godot / Unreal framing brackets)
        constexpr float bLen = 24.0f;
        constexpr float bThick = 2.5f;
        core::Color4 bCol{0.35f, 0.70f, 0.95f, 0.90f};

        renderer.DrawQuad({-gW * 0.5f + bLen * 0.5f, gH * 0.5f}, {bLen, bThick}, bCol);
        renderer.DrawQuad({-gW * 0.5f, gH * 0.5f - bLen * 0.5f}, {bThick, bLen}, bCol);
        renderer.DrawQuad({gW * 0.5f - bLen * 0.5f, gH * 0.5f}, {bLen, bThick}, bCol);
        renderer.DrawQuad({gW * 0.5f, gH * 0.5f - bLen * 0.5f}, {bThick, bLen}, bCol);
        renderer.DrawQuad({-gW * 0.5f + bLen * 0.5f, -gH * 0.5f}, {bLen, bThick}, bCol);
        renderer.DrawQuad({-gW * 0.5f, -gH * 0.5f + bLen * 0.5f}, {bThick, bLen}, bCol);
        renderer.DrawQuad({gW * 0.5f - bLen * 0.5f, -gH * 0.5f}, {bLen, bThick}, bCol);
        renderer.DrawQuad({gW * 0.5f, -gH * 0.5f + bLen * 0.5f}, {bThick, bLen}, bCol);
    }

    // Selected Entity Bounding Box & Transform Handles
    if (m_selectedEntity.IsValid() && m_selectedEntity.HasComponent<scene::TransformComponent>()) {
        const auto& tc = m_selectedEntity.GetComponent<scene::TransformComponent>();
        core::Vec2 sz = tc.scale;
        if (m_selectedEntity.HasComponent<scene::BoxCollider2DComponent>())
            sz = m_selectedEntity.GetComponent<scene::BoxCollider2DComponent>().size;
        if (sz.x < 12.0f) sz.x = 12.0f;
        if (sz.y < 12.0f) sz.y = 12.0f;

        constexpr float t = 2.0f;
        core::Color4 selCol{0.28f, 0.65f, 0.95f, 1.0f}; // Godot accent selection blue

        // Bounding box outline
        renderer.DrawQuad({tc.position.x, tc.position.y + sz.y * 0.5f}, {sz.x + t, t}, selCol);
        renderer.DrawQuad({tc.position.x, tc.position.y - sz.y * 0.5f}, {sz.x + t, t}, selCol);
        renderer.DrawQuad({tc.position.x - sz.x * 0.5f, tc.position.y}, {t, sz.y + t}, selCol);
        renderer.DrawQuad({tc.position.x + sz.x * 0.5f, tc.position.y}, {t, sz.y + t}, selCol);

        // 4 Corner resize handles
        constexpr float h = 6.0f;
        core::Color4 hCol{1.0f, 1.0f, 1.0f, 1.0f};
        renderer.DrawQuad({tc.position.x - sz.x * 0.5f, tc.position.y + sz.y * 0.5f}, {h, h}, hCol);
        renderer.DrawQuad({tc.position.x + sz.x * 0.5f, tc.position.y + sz.y * 0.5f}, {h, h}, hCol);
        renderer.DrawQuad({tc.position.x - sz.x * 0.5f, tc.position.y - sz.y * 0.5f}, {h, h}, hCol);
        renderer.DrawQuad({tc.position.x + sz.x * 0.5f, tc.position.y - sz.y * 0.5f}, {h, h}, hCol);

        // Center origin crosshair
        renderer.DrawQuad(tc.position, {8.0f, 1.5f}, selCol);
        renderer.DrawQuad(tc.position, {1.5f, 8.0f}, selCol);

        // Active Transform Tool Gizmo Arms
        if (m_transformTool == TransformTool::Move) {
            // X-axis arrow (Red) & Y-axis arrow (Green)
            renderer.DrawQuad({tc.position.x + 24.0f, tc.position.y}, {40.0f, 3.0f}, core::Color4{0.92f, 0.25f, 0.25f, 1.0f});
            renderer.DrawQuad({tc.position.x + 44.0f, tc.position.y}, {8.0f, 8.0f}, core::Color4{0.92f, 0.25f, 0.25f, 1.0f});
            renderer.DrawQuad({tc.position.x, tc.position.y + 24.0f}, {3.0f, 40.0f}, core::Color4{0.25f, 0.85f, 0.35f, 1.0f});
            renderer.DrawQuad({tc.position.x, tc.position.y + 44.0f}, {8.0f, 8.0f}, core::Color4{0.25f, 0.85f, 0.35f, 1.0f});
        } else if (m_transformTool == TransformTool::Rotate) {
            renderer.DrawQuad({tc.position.x, tc.position.y + sz.y * 0.5f + 16.0f}, {2.0f, 24.0f}, core::Color4{0.95f, 0.80f, 0.20f, 1.0f});
            renderer.DrawQuad({tc.position.x, tc.position.y + sz.y * 0.5f + 28.0f}, {9.0f, 9.0f}, core::Color4{0.95f, 0.80f, 0.20f, 1.0f});
        } else if (m_transformTool == TransformTool::Scale) {
            core::Color4 sCol{0.95f, 0.60f, 0.20f, 1.0f};
            renderer.DrawQuad({tc.position.x + sz.x * 0.5f, tc.position.y}, {8.0f, 8.0f}, sCol);
            renderer.DrawQuad({tc.position.x, tc.position.y + sz.y * 0.5f}, {8.0f, 8.0f}, sCol);
        }
    }

    // Physics Collider Wireframe Overlay
    if (m_showColliders) {
        m_debugger.SetShowColliders(true);
        std::vector<renderer::DebugBox> debugBoxes;
        for (auto& entity : activeScene.GetAllEntities()) {
            if (!entity.HasComponent<scene::BoxCollider2DComponent>() ||
                !entity.HasComponent<scene::TransformComponent>()) continue;
            const auto& etc = entity.GetComponent<scene::TransformComponent>();
            const auto& ebc = entity.GetComponent<scene::BoxCollider2DComponent>();
            debugBoxes.push_back({etc.position + ebc.offset, ebc.size, ebc.isTrigger});
        }
        m_debugger.RenderBoxes(renderer, debugBoxes);
    }
}

// ─── Helpers ─────────────────────────────────────────────────────────────────

const char* EditorLayer::GetEntityIcon(scene::Entity& entity) {
    if (!entity.IsValid()) return "[o]";
    const auto& tag = entity.GetTag();
    if (tag == "Player")                                       return "[CHR]";
    if (tag == "MainCamera")                                   return "[CAM]";
    if (tag == "Ground" || tag.find("Platform") != std::string::npos) return "[GEO]";
    if (tag == "Gem" || tag.find("Collect") != std::string::npos)    return "[GEM]";
    if (tag == "Spikes" || tag == "Hazard")                   return "[HAZ]";
    if (tag == "Goal")                                        return "[END]";
    if (entity.HasComponent<scene::SpriteRendererComponent>())return "[SPR]";
    return "[OBJ]";
}

// ─── MAIN RENDER ─────────────────────────────────────────────────────────────

void EditorLayer::RenderUI(scene::Scene& activeScene, renderer::SpriteRenderer& /*renderer*/, float dt) {
    // Update real-time stats
    core::MemoryStats mem = core::Profiler::GetProcessMemory();
    m_fps = dt > 0.0001f ? (1.0f / dt) : 0.0f;
    m_ramMB = mem.WorkingSetMB();

    ImGuiIO& io = ImGui::GetIO();
    float winW = io.DisplaySize.x;
    float winH = io.DisplaySize.y;

    RenderMenuBar(activeScene);
    RenderToolbar(activeScene);

    float topOffset = GetTopOffset(); // 60px
    float toolstripH = GetViewportToolstripHeight(); // 30px
    float statusBarH = GetStatusBarHeight(); // 24px

    float contentH = winH - topOffset - statusBarH;
    float viewportH = contentH - m_bottomPanelHeight - toolstripH;
    if (viewportH < 100.0f) viewportH = 100.0f;
    float viewportW = winW - m_leftPanelWidth - m_rightPanelWidth;
    if (viewportW < 100.0f) viewportW = 100.0f;

    if (m_currentWorkspace == WorkspaceMode::TwoD) {
        // ── 1. Viewport Toolstrip (Sub-bar directly above 2D Canvas) ──
        RenderViewportToolstrip(activeScene, m_leftPanelWidth, topOffset, viewportW);

        // ── 2. Left Column: Canonical Godot 4 Split Docks ──
        // Upper Left: Scene Hierarchy Dock (58% height)
        // Lower Left: FileSystem Dock (42% height)
        float sceneDockH = std::floor(contentH * 0.58f);
        float fsDockH = contentH - sceneDockH;
        ImGuiWindowFlags dockFlags = ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize |
                                     ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings;

        ImGui::SetNextWindowPos(ImVec2(0, topOffset));
        ImGui::SetNextWindowSize(ImVec2(m_leftPanelWidth, sceneDockH));
        if (ImGui::Begin("Scene##LeftTopDock", nullptr, dockFlags)) {
            RenderHierarchyPanel(activeScene);
            ImGui::End();
        }

        ImGui::SetNextWindowPos(ImVec2(0, topOffset + sceneDockH));
        ImGui::SetNextWindowSize(ImVec2(m_leftPanelWidth, fsDockH));
        if (ImGui::Begin("FileSystem##LeftBottomDock", nullptr, dockFlags)) {
            RenderAssetBrowserPanel(activeScene);
            ImGui::End();
        }

        // ── 3. Right Column: Inspector Dock (Full Vertical Height) ──
        ImGui::SetNextWindowPos(ImVec2(winW - m_rightPanelWidth, topOffset));
        ImGui::SetNextWindowSize(ImVec2(m_rightPanelWidth, contentH));
        RenderRightPanel(activeScene);

        // ── 4. Center Column Bottom: Output Drawer (Under 2D Viewport) ──
        ImGui::SetNextWindowPos(ImVec2(m_leftPanelWidth, topOffset + toolstripH + viewportH));
        ImGui::SetNextWindowSize(ImVec2(viewportW, m_bottomPanelHeight));
        RenderBottomPanel(activeScene);
    } else if (m_currentWorkspace == WorkspaceMode::Script) {
        RenderScriptWorkspace();
    } else if (m_currentWorkspace == WorkspaceMode::Academy) {
        RenderAcademyWorkspace();
    }

    // ── 5. Status Bar ──
    ImGui::SetNextWindowPos(ImVec2(0, winH - statusBarH));
    ImGui::SetNextWindowSize(ImVec2(winW, statusBarH));
    ImGuiWindowFlags sbFlags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                               ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoSavedSettings;
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.098f, 0.106f, 0.129f, 1.00f));
    if (ImGui::Begin("##StatusBar", nullptr, sbFlags)) {
        ImGui::Text("  AKIRA Engine v0.1.0  |  OpenGL 3.3 Core  |  Entities: %d  |  FPS: %.0f  |  RAM: %.1f MB  |  Zoom: %.1fx  |  Camera: (%.0f, %.0f)  |  Cursor: (%.0f, %.0f)",
            static_cast<int>(activeScene.GetEntityCount()), m_fps, m_ramMB, m_cameraZoom, m_cameraPosition.x, m_cameraPosition.y, m_cursorWorldX, m_cursorWorldY);
        ImGui::End();
    }
    ImGui::PopStyleColor();
}

// ─── Menu Bar ────────────────────────────────────────────────────────────────

void EditorLayer::RenderMenuBar(scene::Scene& activeScene) {
    if (ImGui::BeginMainMenuBar()) {
        // Branding Pill
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.35f, 0.70f, 0.95f, 1.00f));
        if (m_fontBold) ImGui::PushFont(m_fontBold);
        ImGui::Text("AKIRA");
        if (m_fontBold) ImGui::PopFont();
        ImGui::PopStyleColor();

        ImGui::SameLine();
        ImGui::TextDisabled("|");
        ImGui::SameLine();

        if (ImGui::BeginMenu("Scene")) {
            if (ImGui::MenuItem("New Scene", "Ctrl+N", false, !IsPlayMode())) {
                PushUndoSnapshot(activeScene);
                activeScene = scene::Scene();
                m_selectedEntity = scene::Entity();
                PushLog("Created new empty scene", 0);
            }
            if (ImGui::MenuItem("Open Scene...", "Ctrl+O")) {
                LoadSceneFromPath(activeScene, m_activeScenePath);
            }
            if (ImGui::MenuItem("Save Scene", "Ctrl+S")) {
                SaveActiveScene(activeScene);
            }
            ImGui::Separator();
            if (ImGui::MenuItem("Export Standalone Windows Build...")) {
                core::AssetManager::EnsureProjectRootWorkingDir();
                core::ExportConfig cfg;
                cfg.gameTitle = "First Steps";
                cfg.projectPath = m_projectRoot;
                cfg.outputDir = "exports/FirstSteps_Windows";
                cfg.runtimeExecutablePath = "build/bin/AkiraVerticalSlice.exe";
                if (core::ProjectExporter::ExportWindowsBuild(cfg)) {
                    PushLog("Standalone Windows build exported to exports/FirstSteps_Windows/", 0);
                } else {
                    PushLog("Failed to export Windows build", 2);
                }
            }
            ImGui::EndMenu();
        }

        if (ImGui::BeginMenu("Edit")) {
            if (ImGui::MenuItem("Undo", "Ctrl+Z", false, CanUndo() && !IsPlayMode())) {
                Undo(activeScene);
            }
            if (ImGui::MenuItem("Redo", "Ctrl+Y", false, CanRedo() && !IsPlayMode())) {
                Redo(activeScene);
            }
            ImGui::Separator();
            if (ImGui::MenuItem("Delete Selected", "Del", false, m_selectedEntity.IsValid() && !IsPlayMode())) {
                PushUndoSnapshot(activeScene);
                activeScene.DestroyEntity(m_selectedEntity);
                m_selectedEntity = scene::Entity();
            }
            ImGui::EndMenu();
        }

        if (ImGui::BeginMenu("Entity")) {
            if (ImGui::MenuItem("Create Empty Entity")) {
                PushUndoSnapshot(activeScene);
                auto e = activeScene.CreateEntity("New Entity");
                e.GetComponent<scene::TransformComponent>().scale = {32.0f, 32.0f};
                m_selectedEntity = e;
            }
            if (ImGui::MenuItem("Create Sprite2D")) {
                PushUndoSnapshot(activeScene);
                auto e = activeScene.CreateEntity("Sprite");
                e.GetComponent<scene::TransformComponent>().scale = {48.0f, 48.0f};
                e.AddComponent<scene::SpriteRendererComponent>(core::Color4::White());
                m_selectedEntity = e;
            }
            if (ImGui::MenuItem("Create Camera2D")) {
                PushUndoSnapshot(activeScene);
                auto e = activeScene.CreateEntity("MainCamera");
                e.GetComponent<scene::TransformComponent>().scale = {32.0f, 32.0f};
                e.AddComponent<scene::Camera2DComponent>(1.0f, true);
                m_selectedEntity = e;
            }
            if (ImGui::MenuItem("Create StaticBody2D (Platform)")) {
                PushUndoSnapshot(activeScene);
                auto e = activeScene.CreateEntity("Platform");
                e.GetComponent<scene::TransformComponent>().scale = {200.0f, 32.0f};
                e.AddComponent<scene::SpriteRendererComponent>(core::Color4{0.25f, 0.55f, 0.35f, 1.0f});
                e.AddComponent<scene::Rigidbody2DComponent>(scene::RigidbodyType::Static);
                e.AddComponent<scene::BoxCollider2DComponent>(core::Vec2{200.0f, 32.0f});
                m_selectedEntity = e;
            }
            if (ImGui::MenuItem("Create Area2D (Gem Trigger)")) {
                PushUndoSnapshot(activeScene);
                auto e = activeScene.CreateEntity("Gem");
                e.GetComponent<scene::TransformComponent>().scale = {24.0f, 24.0f};
                e.AddComponent<scene::SpriteRendererComponent>(core::Color4{1.0f, 0.85f, 0.1f, 1.0f});
                auto& bc = e.AddComponent<scene::BoxCollider2DComponent>(core::Vec2{24.0f, 24.0f});
                bc.isTrigger = true;
                m_selectedEntity = e;
            }
            if (ImGui::MenuItem("Create Area2D (Hazard Spikes)")) {
                PushUndoSnapshot(activeScene);
                auto e = activeScene.CreateEntity("Spikes");
                e.GetComponent<scene::TransformComponent>().scale = {48.0f, 16.0f};
                e.AddComponent<scene::SpriteRendererComponent>(core::Color4{0.9f, 0.2f, 0.2f, 1.0f});
                auto& bc = e.AddComponent<scene::BoxCollider2DComponent>(core::Vec2{48.0f, 16.0f});
                bc.isTrigger = true;
                m_selectedEntity = e;
            }
            ImGui::EndMenu();
        }

        if (ImGui::BeginMenu("View")) {
            ImGui::MenuItem("Show Grid", nullptr, &m_showGrid);
            ImGui::MenuItem("Show Camera Safe Frame", nullptr, &m_showSafeFrame);
            ImGui::MenuItem("Show Physics Colliders", nullptr, &m_showColliders);
            ImGui::MenuItem("Grid Snapping (16px)", nullptr, &m_snapEnabled);
            ImGui::Separator();
            if (ImGui::MenuItem("Reset Camera View")) ResetCamera();
            if (ImGui::MenuItem("Focus Selected Entity", "F")) {
                if (m_selectedEntity.IsValid() && m_selectedEntity.HasComponent<scene::TransformComponent>())
                    m_cameraPosition = m_selectedEntity.GetComponent<scene::TransformComponent>().position;
            }
            ImGui::EndMenu();
        }

        if (ImGui::BeginMenu("Help")) {
            if (ImGui::MenuItem("AKIRA Academy (Curriculum)")) {
                m_currentWorkspace = WorkspaceMode::Academy;
            }
            if (ImGui::MenuItem("About AKIRA Engine")) {
                PushLog("AKIRA Engine v0.1.0 — Windows-First 2D Game Engine Architecture", 0);
            }
            ImGui::EndMenu();
        }

        ImGui::EndMainMenuBar();
    }
}

// ─── Main Toolbar ────────────────────────────────────────────────────────────

void EditorLayer::RenderToolbar(scene::Scene& activeScene) {
    ImGui::SetNextWindowPos(ImVec2(0, 24));
    ImGui::SetNextWindowSize(ImVec2(ImGui::GetIO().DisplaySize.x, 36));
    ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                             ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoSavedSettings;

    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.110f, 0.122f, 0.149f, 1.00f));
    if (ImGui::Begin("##Toolbar", nullptr, flags)) {
        float toolbarW = ImGui::GetIO().DisplaySize.x;

        // Workspace Mode Switcher (Godot-style 2D | Script | Academy)
        ImVec4 activeTabCol = ImVec4(0.20f, 0.45f, 0.70f, 1.0f);
        ImVec4 inActiveTabCol = ImVec4(0.16f, 0.18f, 0.22f, 1.0f);

        ImGui::PushStyleColor(ImGuiCol_Button, m_currentWorkspace == WorkspaceMode::TwoD ? activeTabCol : inActiveTabCol);
        if (ImGui::Button(" 2D ", ImVec2(52, 24))) m_currentWorkspace = WorkspaceMode::TwoD;
        ImGui::PopStyleColor();

        ImGui::SameLine();
        ImGui::PushStyleColor(ImGuiCol_Button, m_currentWorkspace == WorkspaceMode::Script ? activeTabCol : inActiveTabCol);
        if (ImGui::Button("Script", ImVec2(60, 24))) m_currentWorkspace = WorkspaceMode::Script;
        ImGui::PopStyleColor();

        ImGui::SameLine();
        ImGui::PushStyleColor(ImGuiCol_Button, m_currentWorkspace == WorkspaceMode::Academy ? activeTabCol : inActiveTabCol);
        if (ImGui::Button("Academy", ImVec2(72, 24))) m_currentWorkspace = WorkspaceMode::Academy;
        ImGui::PopStyleColor();

        ImGui::SameLine();
        ImGui::TextDisabled("|");
        ImGui::SameLine();

        // Tool Mode Indicators
        ImGui::PushStyleColor(ImGuiCol_Button, m_transformTool == TransformTool::Select ? activeTabCol : inActiveTabCol);
        if (ImGui::Button("Select (Q)", ImVec2(78, 24))) m_transformTool = TransformTool::Select;
        ImGui::PopStyleColor();
        ImGui::SameLine();
        ImGui::PushStyleColor(ImGuiCol_Button, m_transformTool == TransformTool::Move ? activeTabCol : inActiveTabCol);
        if (ImGui::Button("Move (W)", ImVec2(72, 24))) m_transformTool = TransformTool::Move;
        ImGui::PopStyleColor();

        // ── Center-aligned Play / Pause / Stop Simulation Controls ──
        float centerGroupW = 210.0f;
        float centerX = (toolbarW - centerGroupW) * 0.5f;
        ImGui::SetCursorPosX(centerX);

        if (m_simState == SimulationState::Edit) {
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.18f, 0.58f, 0.32f, 1.0f));
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.24f, 0.70f, 0.38f, 1.0f));
            if (ImGui::Button("  |>  PLAY  ", ImVec2(96, 24))) {
                StartPlayMode(activeScene);
            }
            ImGui::PopStyleColor(2);
        } else {
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.75f, 0.22f, 0.22f, 1.0f));
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.88f, 0.28f, 0.28f, 1.0f));
            if (ImGui::Button("  []  STOP  ", ImVec2(96, 24))) {
                StopPlayMode(activeScene);
            }
            ImGui::PopStyleColor(2);
        }

        ImGui::SameLine();
        if (m_simState == SimulationState::Play) {
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.70f, 0.55f, 0.15f, 1.0f));
            if (ImGui::Button("  ||  PAUSE ", ImVec2(96, 24))) {
                m_simState = SimulationState::Paused;
                PushLog("Simulation paused", 0);
            }
            ImGui::PopStyleColor();
        } else if (m_simState == SimulationState::Paused) {
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.55f, 0.50f, 0.18f, 1.0f));
            if (ImGui::Button("  |>  RESUME", ImVec2(96, 24))) {
                m_simState = SimulationState::Play;
                PushLog("Simulation resumed", 0);
            }
            ImGui::PopStyleColor();
        }

        // ── Right-aligned Status & Project Tag ──
        ImGui::SameLine(toolbarW - 240.0f);
        if (m_simState == SimulationState::Play) {
            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.35f, 0.85f, 0.45f, 1.0f));
            ImGui::Text("(*) RUNNING (%.0f FPS)", m_fps);
        } else if (m_simState == SimulationState::Paused) {
            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.95f, 0.75f, 0.25f, 1.0f));
            ImGui::Text("(||) PAUSED");
        } else {
            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.55f, 0.58f, 0.65f, 1.0f));
            ImGui::Text("(o) EDIT MODE");
        }
        ImGui::PopStyleColor();

        ImGui::SameLine();
        ImGui::TextDisabled("| FirstSteps");

        ImGui::End();
    }
    ImGui::PopStyleColor();
}

// ─── Viewport Toolstrip (Sub-bar above 2D canvas) ─────────────────────────────

void EditorLayer::RenderViewportToolstrip(scene::Scene& activeScene, float x, float y, float width) {
    ImGui::SetNextWindowPos(ImVec2(x, y));
    ImGui::SetNextWindowSize(ImVec2(width, GetViewportToolstripHeight()));
    ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                             ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoSavedSettings;

    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.098f, 0.106f, 0.129f, 1.00f));
    if (ImGui::Begin("##ViewportToolstrip", nullptr, flags)) {
        ImVec4 activeCol = ImVec4(0.20f, 0.45f, 0.70f, 1.0f);
        ImVec4 idleCol = ImVec4(0.16f, 0.18f, 0.22f, 1.0f);

        auto toolBtn = [&](const char* label, TransformTool tool, float w) {
            ImGui::PushStyleColor(ImGuiCol_Button, m_transformTool == tool ? activeCol : idleCol);
            if (ImGui::Button(label, ImVec2(w, 22))) m_transformTool = tool;
            ImGui::PopStyleColor();
        };

        toolBtn("Select (Q)", TransformTool::Select, 72);
        ImGui::SameLine();
        toolBtn("Move (W)", TransformTool::Move, 64);
        ImGui::SameLine();
        toolBtn("Rotate (E)", TransformTool::Rotate, 68);
        ImGui::SameLine();
        toolBtn("Scale (R)", TransformTool::Scale, 64);

        ImGui::SameLine();
        ImGui::TextDisabled("|");
        ImGui::SameLine();

        // Undo / Redo quick buttons
        ImGui::BeginDisabled(!CanUndo() || IsPlayMode());
        if (ImGui::SmallButton("Undo")) Undo(activeScene);
        ImGui::EndDisabled();
        ImGui::SameLine();
        ImGui::BeginDisabled(!CanRedo() || IsPlayMode());
        if (ImGui::SmallButton("Redo")) Redo(activeScene);
        ImGui::EndDisabled();

        ImGui::SameLine();
        ImGui::TextDisabled("|");
        ImGui::SameLine();

        // Grid Toggle
        ImGui::PushStyleColor(ImGuiCol_Button, m_showGrid ? activeCol : idleCol);
        if (ImGui::SmallButton(m_showGrid ? "Grid: ON" : "Grid: OFF")) m_showGrid = !m_showGrid;
        ImGui::PopStyleColor();

        ImGui::SameLine();

        // Snap Toggle
        ImGui::PushStyleColor(ImGuiCol_Button, m_snapEnabled ? activeCol : idleCol);
        if (ImGui::SmallButton(m_snapEnabled ? "Snap: ON" : "Snap: OFF")) m_snapEnabled = !m_snapEnabled;
        ImGui::PopStyleColor();

        ImGui::SameLine();

        // Colliders Toggle
        ImGui::PushStyleColor(ImGuiCol_Button, m_showColliders ? activeCol : idleCol);
        if (ImGui::SmallButton(m_showColliders ? "Coll: ON" : "Coll: OFF")) m_showColliders = !m_showColliders;
        ImGui::PopStyleColor();

        ImGui::SameLine();

        // Safe Frame Toggle
        ImGui::PushStyleColor(ImGuiCol_Button, m_showSafeFrame ? activeCol : idleCol);
        if (ImGui::SmallButton(m_showSafeFrame ? "Frame: ON" : "Frame: OFF")) m_showSafeFrame = !m_showSafeFrame;
        ImGui::PopStyleColor();

        ImGui::SameLine();
        if (ImGui::SmallButton("Reset")) ResetCamera();

        ImGui::End();
    }
    ImGui::PopStyleColor();
}

// ─── Left Panel: Canonical Godot 4 Split Docks ───────────────────────────────

void EditorLayer::RenderLeftPanel(scene::Scene& activeScene) {
    ImGuiIO& io = ImGui::GetIO();
    float winH = io.DisplaySize.y;
    float topOffset = GetTopOffset();
    float contentH = winH - topOffset - GetStatusBarHeight();

    float sceneDockH = std::floor(contentH * 0.58f);
    float fsDockH = contentH - sceneDockH;
    ImGuiWindowFlags dockFlags = ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize |
                                 ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings;

    // 1. Upper Left: Scene Hierarchy Dock
    ImGui::SetNextWindowPos(ImVec2(0, topOffset));
    ImGui::SetNextWindowSize(ImVec2(m_leftPanelWidth, sceneDockH));
    if (ImGui::Begin("Scene##LeftTopDock", nullptr, dockFlags)) {
        RenderHierarchyPanel(activeScene);
        ImGui::End();
    }

    // 2. Lower Left: FileSystem Dock (res:// project tree)
    ImGui::SetNextWindowPos(ImVec2(0, topOffset + sceneDockH));
    ImGui::SetNextWindowSize(ImVec2(m_leftPanelWidth, fsDockH));
    if (ImGui::Begin("FileSystem##LeftBottomDock", nullptr, dockFlags)) {
        RenderAssetBrowserPanel(activeScene);
        ImGui::End();
    }
}

void EditorLayer::RenderHierarchyPanel(scene::Scene& activeScene) {
    // Search bar filter
    ImGui::SetNextItemWidth(-1);
    ImGui::InputTextWithHint("##SearchNodes", "Filter nodes...", m_hierarchyFilter, sizeof(m_hierarchyFilter));

    // Header Toolbar
    ImGui::Spacing();
    if (ImGui::SmallButton("+ Add Node")) {
        ImGui::OpenPopup("AddEntityPopup");
    }
    ImGui::SameLine();
    if (ImGui::SmallButton("- Delete") && m_selectedEntity.IsValid() && !IsPlayMode()) {
        PushUndoSnapshot(activeScene);
        activeScene.DestroyEntity(m_selectedEntity);
        m_selectedEntity = scene::Entity();
    }

    if (ImGui::BeginPopup("AddEntityPopup")) {
        if (ImGui::MenuItem("[o] Empty Entity")) {
            PushUndoSnapshot(activeScene);
            auto e = activeScene.CreateEntity("New Entity");
            e.GetComponent<scene::TransformComponent>().scale = {32.0f, 32.0f};
            m_selectedEntity = e;
        }
        if (ImGui::MenuItem("[SPR] Sprite2D")) {
            PushUndoSnapshot(activeScene);
            auto e = activeScene.CreateEntity("Sprite");
            e.GetComponent<scene::TransformComponent>().scale = {48.0f, 48.0f};
            e.AddComponent<scene::SpriteRendererComponent>(core::Color4::White());
            m_selectedEntity = e;
        }
        if (ImGui::MenuItem("[CAM] Camera2D")) {
            PushUndoSnapshot(activeScene);
            auto e = activeScene.CreateEntity("MainCamera");
            e.GetComponent<scene::TransformComponent>().scale = {32.0f, 32.0f};
            e.AddComponent<scene::Camera2DComponent>(1.0f, true);
            m_selectedEntity = e;
        }
        if (ImGui::MenuItem("[GEO] StaticBody2D (Platform)")) {
            PushUndoSnapshot(activeScene);
            auto e = activeScene.CreateEntity("Platform");
            e.GetComponent<scene::TransformComponent>().scale = {200.0f, 32.0f};
            e.AddComponent<scene::SpriteRendererComponent>(core::Color4{0.25f, 0.55f, 0.35f, 1.0f});
            e.AddComponent<scene::Rigidbody2DComponent>(scene::RigidbodyType::Static);
            e.AddComponent<scene::BoxCollider2DComponent>(core::Vec2{200.0f, 32.0f});
            m_selectedEntity = e;
        }
        if (ImGui::MenuItem("[GEM] Area2D (Gem Trigger)")) {
            PushUndoSnapshot(activeScene);
            auto e = activeScene.CreateEntity("Gem");
            e.GetComponent<scene::TransformComponent>().scale = {24.0f, 24.0f};
            e.AddComponent<scene::SpriteRendererComponent>(core::Color4{1.0f, 0.85f, 0.1f, 1.0f});
            auto& bc = e.AddComponent<scene::BoxCollider2DComponent>(core::Vec2{24.0f, 24.0f});
            bc.isTrigger = true;
            m_selectedEntity = e;
        }
        if (ImGui::MenuItem("[HAZ] Area2D (Hazard Spikes)")) {
            PushUndoSnapshot(activeScene);
            auto e = activeScene.CreateEntity("Spikes");
            e.GetComponent<scene::TransformComponent>().scale = {48.0f, 16.0f};
            e.AddComponent<scene::SpriteRendererComponent>(core::Color4{0.9f, 0.2f, 0.2f, 1.0f});
            auto& bc = e.AddComponent<scene::BoxCollider2DComponent>(core::Vec2{48.0f, 16.0f});
            bc.isTrigger = true;
            m_selectedEntity = e;
        }
        ImGui::EndPopup();
    }

    ImGui::Separator();
    ImGui::Spacing();

    // Node Tree
    for (auto& entity : activeScene.GetAllEntities()) {
        const std::string& tag = entity.GetTag();

        // Apply filter if specified
        if (m_hierarchyFilter[0] != '\0') {
            std::string lowerTag = tag;
            std::transform(lowerTag.begin(), lowerTag.end(), lowerTag.begin(), ::tolower);
            std::string filterStr = m_hierarchyFilter;
            std::transform(filterStr.begin(), filterStr.end(), filterStr.begin(), ::tolower);
            if (lowerTag.find(filterStr) == std::string::npos) continue;
        }

        bool isSelected = (m_selectedEntity == entity);

        // Visual Node Type Badge & Color
        const char* icon = GetEntityIcon(entity);
        ImVec4 badgeCol = ImVec4(0.55f, 0.58f, 0.62f, 1.0f);
        if (tag == "Player")        badgeCol = ImVec4(0.35f, 0.75f, 1.0f, 1.0f);
        else if (tag == "MainCamera") badgeCol = ImVec4(0.75f, 0.50f, 0.95f, 1.0f);
        else if (tag == "Gem")      badgeCol = ImVec4(0.98f, 0.85f, 0.25f, 1.0f);
        else if (tag == "Spikes")   badgeCol = ImVec4(0.95f, 0.35f, 0.35f, 1.0f);
        else if (tag == "Goal")     badgeCol = ImVec4(0.30f, 0.85f, 0.95f, 1.0f);
        else if (tag.find("Platform") != std::string::npos || tag == "Ground")
            badgeCol = ImVec4(0.35f, 0.80f, 0.50f, 1.0f);

        ImGui::PushStyleColor(ImGuiCol_Text, badgeCol);
        ImGui::Text("%s", icon);
        ImGui::PopStyleColor();
        ImGui::SameLine();

        // Godot Node Class Type Suffix
        const char* typeBadge = "";
        if (tag == "Player") typeBadge = " (CharacterBody2D)";
        else if (tag == "Ground" || tag.find("Platform") != std::string::npos) typeBadge = " (StaticBody2D)";
        else if (tag == "Gem" || tag == "Spikes" || tag == "Goal") typeBadge = " (Area2D)";
        else if (tag == "MainCamera") typeBadge = " (Camera2D)";
        else if (entity.HasComponent<scene::SpriteRendererComponent>()) typeBadge = " (Sprite2D)";

        std::string fullLabel = tag + typeBadge;
        float itemW = ImGui::GetContentRegionAvail().x - 44.0f;
        if (ImGui::Selectable(fullLabel.c_str(), isSelected, ImGuiSelectableFlags_None, ImVec2(itemW, 0))) {
            m_selectedEntity = entity;
        }
        ImGui::SameLine();
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.45f, 0.50f, 0.58f, 1.0f));
        ImGui::Text("[v]");
        ImGui::SameLine();
        ImGui::Text("[L]");
        ImGui::PopStyleColor();

        // Context Menu on Right Click
        if (ImGui::BeginPopupContextItem()) {
            m_selectedEntity = entity;
            if (ImGui::MenuItem("Focus Viewport (F)")) {
                if (entity.HasComponent<scene::TransformComponent>())
                    m_cameraPosition = entity.GetComponent<scene::TransformComponent>().position;
            }
            if (ImGui::MenuItem("Duplicate")) {
                PushUndoSnapshot(activeScene);
                auto newEnt = activeScene.CreateEntity(tag + "_Copy");
                if (entity.HasComponent<scene::TransformComponent>())
                    newEnt.GetComponent<scene::TransformComponent>() = entity.GetComponent<scene::TransformComponent>();
                if (entity.HasComponent<scene::SpriteRendererComponent>())
                    newEnt.AddComponent<scene::SpriteRendererComponent>() = entity.GetComponent<scene::SpriteRendererComponent>();
                if (entity.HasComponent<scene::Camera2DComponent>())
                    newEnt.AddComponent<scene::Camera2DComponent>() = entity.GetComponent<scene::Camera2DComponent>();
                if (entity.HasComponent<scene::Rigidbody2DComponent>())
                    newEnt.AddComponent<scene::Rigidbody2DComponent>() = entity.GetComponent<scene::Rigidbody2DComponent>();
                if (entity.HasComponent<scene::BoxCollider2DComponent>())
                    newEnt.AddComponent<scene::BoxCollider2DComponent>() = entity.GetComponent<scene::BoxCollider2DComponent>();
                if (entity.HasComponent<scene::ScriptComponent>())
                    newEnt.AddComponent<scene::ScriptComponent>() = entity.GetComponent<scene::ScriptComponent>();
                m_selectedEntity = newEnt;
            }
            ImGui::Separator();
            if (ImGui::MenuItem("Delete")) {
                PushUndoSnapshot(activeScene);
                activeScene.DestroyEntity(entity);
                m_selectedEntity = scene::Entity();
            }
            ImGui::EndPopup();
        }
    }
}

// ─── Right Panel: Inspector Dock ─────────────────────────────────────────────

void EditorLayer::RenderRightPanel(scene::Scene& activeScene) {
    ImGuiWindowFlags flags = ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize |
                             ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings;

    if (ImGui::Begin("Inspector##RightPanel", nullptr, flags)) {
        RenderInspectorPanel(activeScene);
        ImGui::End();
    }
}

void EditorLayer::RenderInspectorPanel(scene::Scene& activeScene) {
    if (!m_selectedEntity.IsValid()) {
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.35f, 0.70f, 0.95f, 1.0f));
        if (m_fontBold) ImGui::PushFont(m_fontBold);
        ImGui::Text("INSPECTOR");
        if (m_fontBold) ImGui::PopFont();
        ImGui::PopStyleColor();
        ImGui::Separator();
        ImGui::Spacing();
        ImGui::TextDisabled("No entity selected.");
        ImGui::TextWrapped("Select an entity from the Scene Hierarchy or click directly inside the 2D Viewport.");
        return;
    }

    // Entity Header Card with Icon and Bold Title
    const char* icon = GetEntityIcon(m_selectedEntity);
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.35f, 0.70f, 0.95f, 1.0f));
    if (m_fontBold) ImGui::PushFont(m_fontBold);
    ImGui::Text("%s %s", icon, m_selectedEntity.GetTag().c_str());
    if (m_fontBold) ImGui::PopFont();
    ImGui::PopStyleColor();

    if (m_fontCode) ImGui::PushFont(m_fontCode);
    ImGui::TextDisabled("UUID: %s", m_selectedEntity.GetUUID().ToString().c_str());
    if (m_fontCode) ImGui::PopFont();

    ImGui::Separator();
    ImGui::Spacing();

    // Rename Entity Tag
    char tagBuf[128]{};
    strncpy_s(tagBuf, m_selectedEntity.GetTag().c_str(), sizeof(tagBuf) - 1);
    ImGui::Columns(2, nullptr, false);
    ImGui::SetColumnWidth(0, 75.0f);
    ImGui::Text("Name");
    ImGui::NextColumn();
    ImGui::SetNextItemWidth(-1);
    if (ImGui::InputText("##TagName", tagBuf, sizeof(tagBuf))) {
        m_selectedEntity.SetTag(tagBuf);
    }
    ImGui::Columns(1);
    ImGui::Spacing();

    // Filter bar
    ImGui::SetNextItemWidth(-1);
    ImGui::InputTextWithHint("##FilterProps", "Filter properties...", m_inspectorFilter, sizeof(m_inspectorFilter));
    ImGui::Spacing();

    if (ImGui::BeginTabBar("InspectorTabBar")) {
        if (ImGui::BeginTabItem("Inspector")) {
            // ── 1. Transform Component Card ──
            if (m_selectedEntity.HasComponent<scene::TransformComponent>()) {
                ImGui::PushStyleColor(ImGuiCol_Header, ImVec4(0.18f, 0.32f, 0.50f, 0.75f));
                if (ImGui::CollapsingHeader("Transform", ImGuiTreeNodeFlags_DefaultOpen)) {
                    auto& tc = m_selectedEntity.GetComponent<scene::TransformComponent>();

                    // Colored X/Y Position
                    DrawVec2Control("Position", tc.position, 0.0f, 1.0f);

                    // Rotation with Degree Suffix
                    ImGui::Columns(2, nullptr, false);
                    ImGui::SetColumnWidth(0, 75.0f);
                    ImGui::Text("Rotation");
                    ImGui::NextColumn();
                    ImGui::SetNextItemWidth(-1);
                    ImGui::DragFloat("##Rot", &tc.rotation, 1.0f, -360.0f, 360.0f, "%.1f deg");
                    ImGui::Columns(1);

                    // Colored X/Y Scale
                    DrawVec2Control("Scale", tc.scale, 1.0f, 1.0f);
                }
                ImGui::PopStyleColor();
            }

            // ── 2. Sprite2D Component Card ──
            if (m_selectedEntity.HasComponent<scene::SpriteRendererComponent>()) {
                ImGui::PushStyleColor(ImGuiCol_Header, ImVec4(0.40f, 0.28f, 0.16f, 0.75f));
                if (ImGui::CollapsingHeader("Sprite2D", ImGuiTreeNodeFlags_DefaultOpen)) {
                    auto& sc = m_selectedEntity.GetComponent<scene::SpriteRendererComponent>();

                    ImGui::Columns(2, nullptr, false);
                    ImGui::SetColumnWidth(0, 75.0f);
                    ImGui::Text("Color");
                    ImGui::NextColumn();
                    ImGui::SetNextItemWidth(-1);
                    ImGui::ColorEdit4("##Color", &sc.color.r, ImGuiColorEditFlags_AlphaBar | ImGuiColorEditFlags_NoInputs);
                    ImGui::Columns(1);

                    ImGui::Columns(2, nullptr, false);
                    ImGui::SetColumnWidth(0, 75.0f);
                    ImGui::Text("Layer");
                    ImGui::NextColumn();
                    ImGui::SetNextItemWidth(-1);
                    ImGui::InputInt("##Layer", &sc.sortingLayer);
                    ImGui::Columns(1);
                }
                ImGui::PopStyleColor();
            }

            // ── 3. CharacterBody2D / Rigidbody2D Component Card ──
            if (m_selectedEntity.HasComponent<scene::Rigidbody2DComponent>()) {
                ImGui::PushStyleColor(ImGuiCol_Header, ImVec4(0.18f, 0.42f, 0.28f, 0.75f));
                if (ImGui::CollapsingHeader("CharacterBody2D", ImGuiTreeNodeFlags_DefaultOpen)) {
                    auto& rb = m_selectedEntity.GetComponent<scene::Rigidbody2DComponent>();
                    const char* types[] = {"Static", "Kinematic", "Dynamic"};
                    int curType = static_cast<int>(rb.type);

                    ImGui::Columns(2, nullptr, false);
                    ImGui::SetColumnWidth(0, 75.0f);
                    ImGui::Text("Type");
                    ImGui::NextColumn();
                    ImGui::SetNextItemWidth(-1);
                    if (ImGui::Combo("##RbType", &curType, types, 3))
                        rb.type = static_cast<scene::RigidbodyType>(curType);
                    ImGui::Columns(1);

                    ImGui::Columns(2, nullptr, false);
                    ImGui::SetColumnWidth(0, 75.0f);
                    ImGui::Text("Mass");
                    ImGui::NextColumn();
                    ImGui::SetNextItemWidth(-1);
                    ImGui::DragFloat("##Mass", &rb.mass, 0.1f, 0.1f, 100.0f, "%.1f kg");
                    ImGui::Columns(1);

                    ImGui::Columns(2, nullptr, false);
                    ImGui::SetColumnWidth(0, 75.0f);
                    ImGui::Text("Gravity");
                    ImGui::NextColumn();
                    ImGui::SetNextItemWidth(-1);
                    ImGui::DragFloat("##Grav", &rb.gravityScale, 0.1f, -5.0f, 5.0f, "%.1fx");
                    ImGui::Columns(1);

                    ImGui::Columns(2, nullptr, false);
                    ImGui::SetColumnWidth(0, 75.0f);
                    ImGui::Text("Fixed Rot");
                    ImGui::NextColumn();
                    ImGui::Checkbox("##FixRot", &rb.fixedRotation);
                    ImGui::Columns(1);

                    // Readout of live linear velocity
                    DrawVec2Control("Velocity", rb.linearVelocity, 0.0f, 0.0f);
                }
                ImGui::PopStyleColor();
            }

            // ── 4. BoxCollider2D Component Card ──
            if (m_selectedEntity.HasComponent<scene::BoxCollider2DComponent>()) {
                ImGui::PushStyleColor(ImGuiCol_Header, ImVec4(0.45f, 0.32f, 0.18f, 0.75f));
                if (ImGui::CollapsingHeader("BoxCollider2D", ImGuiTreeNodeFlags_DefaultOpen)) {
                    auto& bc = m_selectedEntity.GetComponent<scene::BoxCollider2DComponent>();
                    DrawVec2Control("Size", bc.size, 16.0f, 1.0f);
                    DrawVec2Control("Offset", bc.offset, 0.0f, 1.0f);

                    ImGui::Columns(2, nullptr, false);
                    ImGui::SetColumnWidth(0, 75.0f);
                    ImGui::Text("Trigger");
                    ImGui::NextColumn();
                    ImGui::Checkbox("Is Sensor", &bc.isTrigger);
                    ImGui::Columns(1);
                }
                ImGui::PopStyleColor();
            }

            // ── 5. Camera2D Component Card ──
            if (m_selectedEntity.HasComponent<scene::Camera2DComponent>()) {
                ImGui::PushStyleColor(ImGuiCol_Header, ImVec4(0.28f, 0.22f, 0.45f, 0.75f));
                if (ImGui::CollapsingHeader("Camera2D", ImGuiTreeNodeFlags_DefaultOpen)) {
                    auto& cc = m_selectedEntity.GetComponent<scene::Camera2DComponent>();

                    ImGui::Columns(2, nullptr, false);
                    ImGui::SetColumnWidth(0, 75.0f);
                    ImGui::Text("Zoom");
                    ImGui::NextColumn();
                    ImGui::SetNextItemWidth(-1);
                    ImGui::DragFloat("##CamZoom", &cc.zoom, 0.05f, 0.1f, 8.0f, "%.2fx");
                    ImGui::Columns(1);

                    ImGui::Columns(2, nullptr, false);
                    ImGui::SetColumnWidth(0, 75.0f);
                    ImGui::Text("Primary");
                    ImGui::NextColumn();
                    ImGui::Checkbox("##CamPrimary", &cc.isPrimary);
                    ImGui::Columns(1);

                    ImGui::Columns(2, nullptr, false);
                    ImGui::SetColumnWidth(0, 75.0f);
                    ImGui::Text("Clear");
                    ImGui::NextColumn();
                    ImGui::ColorEdit4("##CamClear", &cc.clearColor.r, ImGuiColorEditFlags_NoInputs);
                    ImGui::Columns(1);

                    if (ImGui::SmallButton("Remove Camera2D")) {
                        PushUndoSnapshot(activeScene);
                        m_selectedEntity.RemoveComponent<scene::Camera2DComponent>();
                    }
                }
                ImGui::PopStyleColor();
            }

            // ── 6. Script Component Card ──
            if (m_selectedEntity.HasComponent<scene::ScriptComponent>()) {
                ImGui::PushStyleColor(ImGuiCol_Header, ImVec4(0.30f, 0.20f, 0.45f, 0.75f));
                if (ImGui::CollapsingHeader("Script Component", ImGuiTreeNodeFlags_DefaultOpen)) {
                    auto& sc = m_selectedEntity.GetComponent<scene::ScriptComponent>();
                    char clsBuf[128]{};
                    strncpy_s(clsBuf, sc.className.c_str(), sizeof(clsBuf) - 1);

                    ImGui::Columns(2, nullptr, false);
                    ImGui::SetColumnWidth(0, 75.0f);
                    ImGui::Text("Class");
                    ImGui::NextColumn();
                    ImGui::SetNextItemWidth(-1);
                    if (ImGui::InputText("##ScriptCls", clsBuf, sizeof(clsBuf))) {
                        sc.className = clsBuf;
                    }
                    ImGui::Columns(1);

                    ImGui::Columns(2, nullptr, false);
                    ImGui::SetColumnWidth(0, 75.0f);
                    ImGui::Text("Enabled");
                    ImGui::NextColumn();
                    ImGui::Checkbox("##ScriptEnabled", &sc.enabled);
                    ImGui::Columns(1);

                    if (ImGui::Button("Open in Script Editor", ImVec2(-1, 24))) {
                        m_currentWorkspace = WorkspaceMode::Script;
                    }
                    if (ImGui::SmallButton("Remove Script")) {
                        PushUndoSnapshot(activeScene);
                        m_selectedEntity.RemoveComponent<scene::ScriptComponent>();
                    }
                }
                ImGui::PopStyleColor();
            } else if (m_selectedEntity.GetTag() == "Player") {
                ImGui::PushStyleColor(ImGuiCol_Header, ImVec4(0.30f, 0.20f, 0.45f, 0.75f));
                if (ImGui::CollapsingHeader("Native Script: PlayerController", ImGuiTreeNodeFlags_DefaultOpen)) {
                    ImGui::TextDisabled("File: PlayerController.hpp");
                    if (ImGui::Button("Open in Script Editor", ImVec2(-1, 24))) {
                        m_currentWorkspace = WorkspaceMode::Script;
                    }
                }
                ImGui::PopStyleColor();
            }

            // ── Action Buttons Footer ──
            ImGui::Spacing();
            ImGui::Separator();
            ImGui::Spacing();

            float availW = ImGui::GetContentRegionAvail().x;
            if (ImGui::Button("+ Add Component", ImVec2(availW, 26))) {
                ImGui::OpenPopup("AddCompPopup");
            }

            if (ImGui::BeginPopup("AddCompPopup")) {
                if (!m_selectedEntity.HasComponent<scene::SpriteRendererComponent>() && ImGui::MenuItem("Sprite2D")) {
                    PushUndoSnapshot(activeScene);
                    m_selectedEntity.AddComponent<scene::SpriteRendererComponent>(core::Color4::White());
                }
                if (!m_selectedEntity.HasComponent<scene::Camera2DComponent>() && ImGui::MenuItem("Camera2D")) {
                    PushUndoSnapshot(activeScene);
                    m_selectedEntity.AddComponent<scene::Camera2DComponent>(1.0f, true);
                }
                if (!m_selectedEntity.HasComponent<scene::Rigidbody2DComponent>() && ImGui::MenuItem("CharacterBody2D (Rigidbody)")) {
                    PushUndoSnapshot(activeScene);
                    m_selectedEntity.AddComponent<scene::Rigidbody2DComponent>(scene::RigidbodyType::Dynamic);
                }
                if (!m_selectedEntity.HasComponent<scene::BoxCollider2DComponent>() && ImGui::MenuItem("BoxCollider2D")) {
                    PushUndoSnapshot(activeScene);
                    core::Vec2 sz = m_selectedEntity.GetComponent<scene::TransformComponent>().scale;
                    m_selectedEntity.AddComponent<scene::BoxCollider2DComponent>(sz);
                }
                if (!m_selectedEntity.HasComponent<scene::ScriptComponent>() && ImGui::MenuItem("Script")) {
                    PushUndoSnapshot(activeScene);
                    m_selectedEntity.AddComponent<scene::ScriptComponent>("PlayerController");
                }
                ImGui::EndPopup();
            }

            ImGui::Spacing();
            if (ImGui::Button("Focus (F)", ImVec2(availW * 0.48f, 24))) {
                if (m_selectedEntity.HasComponent<scene::TransformComponent>())
                    m_cameraPosition = m_selectedEntity.GetComponent<scene::TransformComponent>().position;
            }
            ImGui::SameLine();
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.65f, 0.20f, 0.20f, 1.0f));
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.80f, 0.26f, 0.26f, 1.0f));
            if (ImGui::Button("Delete Entity", ImVec2(availW * 0.48f, 24)) && !IsPlayMode()) {
                PushUndoSnapshot(activeScene);
                activeScene.DestroyEntity(m_selectedEntity);
                m_selectedEntity = scene::Entity();
            }
            ImGui::PopStyleColor(2);

            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem("Signals")) {
            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.35f, 0.70f, 0.95f, 1.0f));
            ImGui::Text("Node Signals & Event Callbacks");
            ImGui::PopStyleColor();
            ImGui::Separator();
            ImGui::Spacing();
            ImGui::BulletText("on_trigger_enter(CollisionEvent)");
            ImGui::TextDisabled("  Fired when sensor trigger overlaps");
            ImGui::Spacing();
            ImGui::BulletText("on_trigger_exit(CollisionEvent)");
            ImGui::TextDisabled("  Fired when sensor trigger overlap ends");
            ImGui::Spacing();
            ImGui::BulletText("on_body_entered(Entity other)");
            ImGui::TextDisabled("  Physics body collision detected");
            ImGui::EndTabItem();
        }

        ImGui::EndTabBar();
    }
}

// ─── Bottom Panel: Tabbed Console / FileSystem / Tools ───────────────────────

void EditorLayer::RenderBottomPanel(scene::Scene& /*activeScene*/) {
    ImGuiWindowFlags flags = ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize |
                             ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings |
                             ImGuiWindowFlags_NoTitleBar;

    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.110f, 0.122f, 0.149f, 1.00f));
    if (ImGui::Begin("##BottomPanel", nullptr, flags)) {
        if (ImGui::BeginTabBar("BottomTabs")) {
            if (ImGui::BeginTabItem("Output")) {
                m_bottomTab = 0;
                RenderConsolePanel();
                ImGui::EndTabItem();
            }
            if (ImGui::BeginTabItem("Sprite Studio")) {
                m_bottomTab = 1;
                RenderSpriteStudioPanel();
                ImGui::EndTabItem();
            }
            if (ImGui::BeginTabItem("Academy")) {
                m_bottomTab = 2;
                RenderAcademyPanel();
                ImGui::EndTabItem();
            }
            ImGui::EndTabBar();
        }
        ImGui::End();
    }
    ImGui::PopStyleColor();
}

void EditorLayer::RenderConsolePanel() {
    // Console Toolbar Filters
    if (ImGui::SmallButton("Clear")) s_logBuffer.clear();
    ImGui::SameLine();

    ImGui::PushStyleColor(ImGuiCol_Button, m_consoleLevelFilter == 0 ? ImVec4(0.20f, 0.45f, 0.70f, 1.0f) : ImVec4(0.16f, 0.18f, 0.22f, 1.0f));
    if (ImGui::SmallButton("All")) m_consoleLevelFilter = 0;
    ImGui::PopStyleColor();

    ImGui::SameLine();
    ImGui::PushStyleColor(ImGuiCol_Button, m_consoleLevelFilter == 1 ? ImVec4(0.20f, 0.45f, 0.70f, 1.0f) : ImVec4(0.16f, 0.18f, 0.22f, 1.0f));
    if (ImGui::SmallButton("Info")) m_consoleLevelFilter = 1;
    ImGui::PopStyleColor();

    ImGui::SameLine();
    ImGui::PushStyleColor(ImGuiCol_Button, m_consoleLevelFilter == 2 ? ImVec4(0.70f, 0.55f, 0.15f, 1.0f) : ImVec4(0.16f, 0.18f, 0.22f, 1.0f));
    if (ImGui::SmallButton("Warnings")) m_consoleLevelFilter = 2;
    ImGui::PopStyleColor();

    ImGui::SameLine();
    ImGui::PushStyleColor(ImGuiCol_Button, m_consoleLevelFilter == 3 ? ImVec4(0.75f, 0.22f, 0.22f, 1.0f) : ImVec4(0.16f, 0.18f, 0.22f, 1.0f));
    if (ImGui::SmallButton("Errors")) m_consoleLevelFilter = 3;
    ImGui::PopStyleColor();

    ImGui::SameLine();
    ImGui::TextDisabled("(%d messages)", static_cast<int>(s_logBuffer.size()));

    ImGui::Separator();

    ImGui::BeginChild("ConsoleScroll", ImVec2(0, 0), false, ImGuiWindowFlags_HorizontalScrollbar);
    if (m_fontCode) ImGui::PushFont(m_fontCode);

    for (const auto& entry : s_logBuffer) {
        if (m_consoleLevelFilter == 1 && entry.level != 0) continue;
        if (m_consoleLevelFilter == 2 && entry.level != 1) continue;
        if (m_consoleLevelFilter == 3 && entry.level != 2) continue;

        ImVec4 col = ImVec4(0.78f, 0.80f, 0.85f, 1.0f);
        const char* lvlTag = "[INFO]";
        if (entry.level == 1) { col = ImVec4(0.95f, 0.82f, 0.35f, 1.0f); lvlTag = "[WARN]"; }
        else if (entry.level == 2) { col = ImVec4(0.95f, 0.35f, 0.35f, 1.0f); lvlTag = "[ERR ]"; }

        ImGui::TextDisabled("[%s] %s ", entry.timestamp.c_str(), lvlTag);
        ImGui::SameLine();
        ImGui::PushStyleColor(ImGuiCol_Text, col);
        ImGui::TextUnformatted(entry.message.c_str());
        ImGui::PopStyleColor();
    }

    if (m_fontCode) ImGui::PopFont();
    if (ImGui::GetScrollY() >= ImGui::GetScrollMaxY())
        ImGui::SetScrollHereY(1.0f);
    ImGui::EndChild();
}

void EditorLayer::RenderAssetBrowserPanel(scene::Scene& activeScene) {
    float availW = ImGui::GetContentRegionAvail().x;
    ImGui::SetNextItemWidth(std::max(80.0f, availW - 64.0f));
    ImGui::InputTextWithHint("##FilterFiles", "Filter files...", m_fileFilter, sizeof(m_fileFilter));
    ImGui::SameLine();
    if (ImGui::SmallButton("Refresh")) {
        RefreshProjectFiles();
        PushLog("Refreshed project FileSystem cache", 0);
    }

    ImGui::TextDisabled("res://%s", m_projectRoot.generic_string().c_str());
    ImGui::Separator();

    std::string filterLower = m_fileFilter;
    std::transform(filterLower.begin(), filterLower.end(), filterLower.begin(), ::tolower);

    ImGui::BeginChild("FileSystemScroll", ImVec2(0, 0), false);
    for (const auto& entry : m_projectFiles) {
        if (!filterLower.empty()) {
            std::string relLower = entry.relativePath;
            std::transform(relLower.begin(), relLower.end(), relLower.begin(), ::tolower);
            if (relLower.find(filterLower) == std::string::npos) continue;
        }

        const char* tag = "[CFG]";
        ImVec4 col = ImVec4(0.60f, 0.65f, 0.75f, 1.0f);
        if (entry.extension == ".scene") {
            tag = "[SCN]";
            col = ImVec4(0.40f, 0.85f, 0.50f, 1.0f);
        } else if (entry.extension == ".hpp" || entry.extension == ".cpp" || entry.extension == ".cs") {
            tag = "[CPP]";
            col = ImVec4(0.95f, 0.65f, 0.25f, 1.0f);
        } else if (entry.extension == ".png" || entry.extension == ".bmp" || entry.extension == ".ppm") {
            tag = "[TEX]";
            col = ImVec4(0.35f, 0.70f, 0.95f, 1.0f);
        } else if (entry.extension == ".wav" || entry.extension == ".ogg") {
            tag = "[SND]";
            col = ImVec4(0.95f, 0.45f, 0.75f, 1.0f);
        }

        ImGui::PushID(entry.relativePath.c_str());
        ImGui::TextColored(col, "%s", tag);
        ImGui::SameLine();
        ImGui::TextUnformatted(entry.relativePath.c_str());

        if (entry.extension == ".scene") {
            ImGui::SameLine();
            if (ImGui::SmallButton("Open")) {
                LoadSceneFromPath(activeScene, entry.fullPath);
            }
        } else if (entry.extension == ".hpp" || entry.extension == ".cpp" || entry.extension == ".cs" ||
                   entry.extension == ".akira" || entry.extension == ".godot" || entry.extension == ".json") {
            ImGui::SameLine();
            if (ImGui::SmallButton("Edit")) {
                OpenFileInScriptWorkspace(entry.fullPath);
                m_currentWorkspace = WorkspaceMode::Script;
            }
        }
        ImGui::PopID();
    }
    ImGui::EndChild();
}

static bool WriteSpriteBmp32(const std::filesystem::path& outPath, uint32_t width, uint32_t height,
                             const std::vector<uint8_t>& rgbaPixels) {
    if (width == 0 || height == 0 || rgbaPixels.size() < static_cast<size_t>(width) * height * 4) return false;
    std::error_code ec;
    std::filesystem::create_directories(outPath.parent_path(), ec);

    std::ofstream f(outPath, std::ios::binary);
    if (!f.is_open()) return false;

    uint32_t pixelDataSize = width * height * 4;
    uint32_t fileSize = 54 + pixelDataSize;

    auto writeU16 = [&](uint16_t v) {
        uint8_t b[2] = {static_cast<uint8_t>(v & 0xFF), static_cast<uint8_t>((v >> 8) & 0xFF)};
        f.write(reinterpret_cast<const char*>(b), 2);
    };
    auto writeU32 = [&](uint32_t v) {
        uint8_t b[4] = {static_cast<uint8_t>(v & 0xFF), static_cast<uint8_t>((v >> 8) & 0xFF),
                        static_cast<uint8_t>((v >> 16) & 0xFF), static_cast<uint8_t>((v >> 24) & 0xFF)};
        f.write(reinterpret_cast<const char*>(b), 4);
    };

    // BITMAPFILEHEADER (14 bytes)
    f.write("BM", 2);
    writeU32(fileSize);
    writeU16(0);
    writeU16(0);
    writeU32(54);

    // BITMAPINFOHEADER (40 bytes)
    writeU32(40);
    writeU32(width);
    writeU32(height);
    writeU16(1);
    writeU16(32);
    writeU32(0);
    writeU32(pixelDataSize);
    writeU32(2835);
    writeU32(2835);
    writeU32(0);
    writeU32(0);

    // BMP rows are bottom-to-top in BGRA order
    for (int y = static_cast<int>(height) - 1; y >= 0; --y) {
        for (uint32_t x = 0; x < width; ++x) {
            size_t idx = (static_cast<size_t>(y) * width + x) * 4;
            uint8_t bgra[4] = {rgbaPixels[idx + 2], rgbaPixels[idx + 1], rgbaPixels[idx + 0], rgbaPixels[idx + 3]};
            f.write(reinterpret_cast<const char*>(bgra), 4);
        }
    }
    return true;
}

void EditorLayer::RenderSpriteStudioPanel() {
    ImVec4 activeCol = ImVec4(0.20f, 0.45f, 0.70f, 1.0f);
    ImVec4 idleCol = ImVec4(0.16f, 0.18f, 0.22f, 1.0f);

    auto toolBtn = [&](const char* label, renderer::DrawTool tool) {
        ImGui::PushStyleColor(ImGuiCol_Button, m_studioTool == tool ? activeCol : idleCol);
        if (ImGui::SmallButton(label)) m_studioTool = tool;
        ImGui::PopStyleColor();
    };

    toolBtn("Pencil", renderer::DrawTool::Pencil);
    ImGui::SameLine();
    toolBtn("Eraser", renderer::DrawTool::Eraser);
    ImGui::SameLine();
    toolBtn("Fill", renderer::DrawTool::Fill);
    ImGui::SameLine();
    toolBtn("Dropper", renderer::DrawTool::EyeDropper);
    ImGui::SameLine();
    if (ImGui::Checkbox("Sym X", &m_studioSymmetry)) {
        m_spriteStudio.SetSymmetryHorizontal(m_studioSymmetry);
    }
    ImGui::SameLine();
    ImGui::ColorEdit4("##PaintCol", &m_studioDrawColor.r, ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_NoLabel);
    ImGui::SameLine();
    if (ImGui::SmallButton("Clear")) m_spriteStudio.Clear();
    ImGui::SameLine();
    ImGui::SetNextItemWidth(130.0f);
    ImGui::InputText("##ExportName", m_studioExportName, sizeof(m_studioExportName));
    ImGui::SameLine();
    if (ImGui::SmallButton("Export BMP")) {
        core::AssetManager::EnsureProjectRootWorkingDir();
        std::filesystem::path outPath = m_projectRoot / "Assets" / m_studioExportName;
        if (WriteSpriteBmp32(outPath, m_spriteStudio.GetWidth(), m_spriteStudio.GetHeight(), m_spriteStudio.GetRgbaData())) {
            RefreshProjectFiles();
            PushLog("Exported Sprite Studio art to " + outPath.string(), 0);
        } else {
            PushLog("Failed to export sprite to " + outPath.string(), 2);
        }
    }

    // Retro Palette Swatches
    static const core::Color4 palette[] = {
        {1.0f, 1.0f, 1.0f, 1.0f}, {0.10f, 0.12f, 0.16f, 1.0f},
        {0.25f, 0.65f, 0.95f, 1.0f}, {0.25f, 0.78f, 0.42f, 1.0f},
        {0.96f, 0.82f, 0.18f, 1.0f}, {0.92f, 0.25f, 0.25f, 1.0f},
        {0.68f, 0.42f, 0.88f, 1.0f}, {0.95f, 0.55f, 0.22f, 1.0f}
    };
    for (int i = 0; i < 8; ++i) {
        ImGui::PushID(i);
        if (ImGui::ColorButton("##Swatch", ImVec4(palette[i].r, palette[i].g, palette[i].b, palette[i].a), 0, ImVec2(16, 16))) {
            m_studioDrawColor = palette[i];
        }
        ImGui::PopID();
        if (i < 7) ImGui::SameLine(0.0f, 4.0f);
    }

    ImVec2 canvasStart = ImGui::GetCursorScreenPos();
    constexpr float cellSz = 7.5f;
    ImDrawList* dl = ImGui::GetWindowDrawList();

    for (uint32_t y = 0; y < 16; ++y) {
        for (uint32_t x = 0; x < 16; ++x) {
            ImVec2 pMin(canvasStart.x + x * cellSz, canvasStart.y + y * cellSz);
            ImVec2 pMax(pMin.x + cellSz, pMin.y + cellSz);
            core::Color4 pix = m_spriteStudio.GetPixel(x, y);
            dl->AddRectFilled(pMin, pMax, ImGui::ColorConvertFloat4ToU32(ImVec4(pix.r, pix.g, pix.b, pix.a)));
            dl->AddRect(pMin, pMax, IM_COL32(36, 38, 44, 255));
        }
    }

    ImGui::InvisibleButton("##SSCanvas", ImVec2(16 * cellSz, 16 * cellSz));
    bool clicked = ImGui::IsItemClicked(ImGuiMouseButton_Left);
    bool active = ImGui::IsItemActive() && ImGui::IsMouseDown(ImGuiMouseButton_Left);
    if (clicked || (active && m_studioTool != renderer::DrawTool::Fill)) {
        ImVec2 mp = ImGui::GetMousePos();
        int cx = static_cast<int>((mp.x - canvasStart.x) / cellSz);
        int cy = static_cast<int>((mp.y - canvasStart.y) / cellSz);
        if (cx >= 0 && cx < 16 && cy >= 0 && cy < 16) {
            if (m_studioTool == renderer::DrawTool::EyeDropper) {
                m_studioDrawColor = m_spriteStudio.GetPixel(static_cast<uint32_t>(cx), static_cast<uint32_t>(cy));
            } else {
                m_spriteStudio.UseTool(m_studioTool, static_cast<uint32_t>(cx), static_cast<uint32_t>(cy), m_studioDrawColor);
            }
        }
    }
}

void EditorLayer::RenderAcademyPanel() {
    ImGui::Text("AKIRA Academy — Offline Learning Workspace");
    ImGui::SameLine();
    if (ImGui::SmallButton("Regenerate Capstone")) {
        core::AssetManager::EnsureProjectRootWorkingDir();
        m_academy.GenerateFirstStepsCapstone(m_projectRoot);
        RefreshProjectFiles();
        PushLog("Generated First Steps capstone project", 0);
    }
    ImGui::SameLine();
    ImGui::SetNextItemWidth(180.0f);
    ImGui::InputTextWithHint("##AcademySearch", "Search concepts/notes...", m_academySearch, sizeof(m_academySearch));
    ImGui::SameLine();
    ImGui::Checkbox("Bookmarks Only", &m_academyBookmarksOnly);
    ImGui::Separator();

    ImGui::BeginChild("AcademyScroll", ImVec2(0, 0), false);
    if (m_academySearch[0] != '\0') {
        auto hits = m_academy.SearchConcepts(m_academySearch);
        ImGui::TextDisabled("Search results (%zu):", hits.size());
        for (const auto& c : hits) {
            ImGui::PushID(c.id.c_str());
            ImGui::BulletText("%s [%s]", c.title.c_str(), c.id.c_str());
            ImGui::TextWrapped("  %s", c.summary.c_str());
            ImGui::SameLine();
            if (ImGui::SmallButton(c.bookmarked ? "Unbookmark" : "Bookmark")) {
                m_academy.SetConceptBookmark(c.id, !c.bookmarked);
            }
            ImGui::PopID();
        }
        ImGui::Separator();
    }

    for (const auto& lesson : m_academy.GetLessons()) {
        if (m_academyBookmarksOnly) {
            bool hasBookmark = false;
            for (const auto& c : lesson.concepts) {
                if (c.bookmarked) { hasBookmark = true; break; }
            }
            if (!hasBookmark) continue;
        }

        const char* statusLabel = "Not Started";
        if (lesson.status == academy::LessonStatus::InProgress) statusLabel = "In Progress";
        else if (lesson.status == academy::LessonStatus::Completed) statusLabel = "Completed";
        else if (lesson.status == academy::LessonStatus::Skipped) statusLabel = "Skipped";

        std::string header = std::to_string(lesson.index) + ". " + lesson.title + " [" + statusLabel + "]";
        if (ImGui::CollapsingHeader(header.c_str())) {
            ImGui::PushID(static_cast<int>(lesson.index));
            ImGui::TextWrapped("%s", lesson.description.c_str());
            if (ImGui::SmallButton("Start")) m_academy.SetLessonStatus(lesson.index, academy::LessonStatus::InProgress);
            ImGui::SameLine();
            if (ImGui::SmallButton("Complete")) m_academy.SetLessonStatus(lesson.index, academy::LessonStatus::Completed);
            ImGui::SameLine();
            if (ImGui::SmallButton("Skip")) m_academy.SetLessonStatus(lesson.index, academy::LessonStatus::Skipped);
            ImGui::Separator();

            for (const auto& cpt : lesson.concepts) {
                if (m_academyBookmarksOnly && !cpt.bookmarked) continue;
                ImGui::PushID(cpt.id.c_str());
                ImGui::BulletText("%s", cpt.title.c_str());
                ImGui::SameLine();
                if (ImGui::SmallButton(cpt.bookmarked ? "Bookmarked" : "Bookmark")) {
                    m_academy.SetConceptBookmark(cpt.id, !cpt.bookmarked);
                }
                ImGui::TextWrapped("  %s", cpt.summary.c_str());

                char noteBuf[256]{};
                strncpy_s(noteBuf, cpt.userNote.c_str(), sizeof(noteBuf) - 1);
                ImGui::SetNextItemWidth(-1);
                if (ImGui::InputTextWithHint("##Note", "Personal note...", noteBuf, sizeof(noteBuf))) {
                    m_academy.SetConceptNote(cpt.id, noteBuf);
                }
                ImGui::PopID();
            }
            ImGui::PopID();
        }
    }
    ImGui::EndChild();
}

void EditorLayer::RenderScriptWorkspace() {
    float topOffset = GetTopOffset();
    float statusBarH = GetStatusBarHeight();
    ImGuiIO& io = ImGui::GetIO();
    float winW = io.DisplaySize.x;
    float winH = io.DisplaySize.y;

    ImGui::SetNextWindowPos(ImVec2(0, topOffset));
    ImGui::SetNextWindowSize(ImVec2(winW, winH - topOffset - statusBarH));
    ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings;

    if (ImGui::Begin("##ScriptWorkspace", nullptr, flags)) {
        // Left Column: Real Project File Tree (240px)
        ImGui::BeginChild("##ScriptTree", ImVec2(240, 0), true);
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.35f, 0.70f, 0.95f, 1.0f));
        ImGui::Text("PROJECT FILES");
        ImGui::PopStyleColor();
        ImGui::SameLine();
        if (ImGui::SmallButton("Refresh")) RefreshProjectFiles();
        ImGui::Separator();

        for (const auto& entry : m_projectFiles) {
            if (entry.extension != ".hpp" && entry.extension != ".cpp" && entry.extension != ".cs" &&
                entry.extension != ".scene" && entry.extension != ".akira" &&
                entry.extension != ".godot" && entry.extension != ".json") {
                continue;
            }
            bool selected = (m_openScriptPath == entry.fullPath);
            if (ImGui::Selectable(entry.relativePath.c_str(), selected)) {
                OpenFileInScriptWorkspace(entry.fullPath);
            }
        }
        ImGui::EndChild();

        ImGui::SameLine();

        // Right Column: Live Editable Code Editor View
        ImGui::BeginChild("##CodeEditor", ImVec2(0, 0), true);
        std::string title = m_openScriptPath.empty() ? "No file open" : m_openScriptPath.generic_string();
        if (m_scriptDirty) title += " *";

        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.85f, 0.65f, 0.25f, 1.0f));
        ImGui::Text("%s", title.c_str());
        ImGui::PopStyleColor();
        ImGui::SameLine();
        ImGui::BeginDisabled(m_openScriptPath.empty());
        if (ImGui::SmallButton("Save File")) {
            std::ofstream out(m_openScriptPath, std::ios::binary);
            if (out.is_open()) {
                out.write(m_scriptEditBuffer.data(), static_cast<std::streamsize>(m_scriptEditBuffer.size()));
                m_scriptDirty = false;
                PushLog("Saved file: " + m_openScriptPath.string(), 0);
            } else {
                PushLog("Failed to save file: " + m_openScriptPath.string(), 2);
            }
        }
        ImGui::EndDisabled();
        ImGui::Separator();

        if (m_fontCode) ImGui::PushFont(m_fontCode);

        static char editScratch[65536];
        size_t copyLen = std::min(m_scriptEditBuffer.size(), sizeof(editScratch) - 1);
        std::memcpy(editScratch, m_scriptEditBuffer.data(), copyLen);
        editScratch[copyLen] = '\0';

        ImVec2 avail = ImGui::GetContentRegionAvail();
        if (ImGui::InputTextMultiline("##ScriptSource", editScratch, sizeof(editScratch), avail,
                                      ImGuiInputTextFlags_AllowTabInput)) {
            m_scriptEditBuffer = editScratch;
            m_scriptDirty = true;
        }

        if (m_fontCode) ImGui::PopFont();

        ImGui::EndChild();
        ImGui::End();
    }
}

void EditorLayer::RenderAcademyWorkspace() {
    float topOffset = GetTopOffset();
    float statusBarH = GetStatusBarHeight();
    ImGuiIO& io = ImGui::GetIO();
    float winW = io.DisplaySize.x;
    float winH = io.DisplaySize.y;

    ImGui::SetNextWindowPos(ImVec2(0, topOffset));
    ImGui::SetNextWindowSize(ImVec2(winW, winH - topOffset - statusBarH));
    ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings;

    if (ImGui::Begin("##AcademyWorkspace", nullptr, flags)) {
        RenderAcademyPanel();
        ImGui::End();
    }
}

void EditorLayer::RenderViewportOverlay(float /*dt*/) {
    // Retained for API compatibility
}

} // namespace akira::editor
