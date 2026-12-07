#include "akira/editor/EditorLayer.hpp"
#include "akira/core/Log.hpp"
#include "akira/core/Profiler.hpp"
#include "akira/core/ProjectExporter.hpp"
#include "akira/core/AssetManager.hpp"
#include "akira/scene/SceneSerializer.hpp"
#include "akira/scene/Prefab.hpp"
#include "akira/scripting/ScriptEngine.hpp"
#include "akira/audio/AudioEngine.hpp"

#include "imgui.h"
#include "backends/imgui_impl_win32.h"
#include "backends/imgui_impl_opengl3.h"

#include <algorithm>
#include <cctype>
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

// ─── Godot 4 Vector Icon Helpers (ImDrawList, zero emojis) ───────────────────
enum class NodeIconKind {
    Entity,
    Character,
    Camera,
    StaticBody,
    Collectible,
    Hazard,
    Goal,
    Sprite
};

static NodeIconKind ClassifyEntityIcon(scene::Entity& entity) {
    if (!entity.IsValid()) return NodeIconKind::Entity;
    const auto& tag = entity.GetTag();
    if (tag == "Player") return NodeIconKind::Character;
    if (tag == "MainCamera" || entity.HasComponent<scene::Camera2DComponent>()) return NodeIconKind::Camera;
    if (tag == "Ground" || tag.find("Platform") != std::string::npos) return NodeIconKind::StaticBody;
    if (tag == "Gem" || tag.find("Collect") != std::string::npos) return NodeIconKind::Collectible;
    if (tag == "Spikes" || tag.find("Hazard") != std::string::npos) return NodeIconKind::Hazard;
    if (tag == "Goal" || tag == "GoalExit") return NodeIconKind::Goal;
    if (entity.HasComponent<scene::SpriteRendererComponent>()) return NodeIconKind::Sprite;
    return NodeIconKind::Entity;
}

static ImU32 GetNodeIconColor(NodeIconKind kind) {
    switch (kind) {
        case NodeIconKind::Character:   return IM_COL32(141, 165, 243, 255); // Godot 2D blue
        case NodeIconKind::Camera:      return IM_COL32(190, 140, 245, 255); // Camera violet
        case NodeIconKind::StaticBody:  return IM_COL32(130, 224, 150, 255); // Physics green
        case NodeIconKind::Collectible: return IM_COL32(250, 215, 65, 255);  // Gold
        case NodeIconKind::Hazard:      return IM_COL32(245, 110, 110, 255); // Hazard coral
        case NodeIconKind::Goal:        return IM_COL32(95, 215, 240, 255);  // Portal cyan
        case NodeIconKind::Sprite:      return IM_COL32(141, 165, 243, 255); // CanvasItem blue
        default:                        return IM_COL32(165, 175, 190, 255);
    }
}

static void DrawGodotNodeIcon(ImDrawList* dl, ImVec2 p, float sz, NodeIconKind kind, ImU32 col) {
    float cx = p.x + sz * 0.5f;
    float cy = p.y + sz * 0.5f;
    switch (kind) {
        case NodeIconKind::Character: {
            dl->AddCircleFilled(ImVec2(cx, p.y + sz * 0.30f), sz * 0.22f, col, 12);
            dl->AddRectFilled(ImVec2(cx - sz * 0.28f, p.y + sz * 0.56f),
                              ImVec2(cx + sz * 0.28f, p.y + sz * 0.90f), col, 3.0f);
            break;
        }
        case NodeIconKind::Camera: {
            dl->AddRectFilled(ImVec2(p.x + sz * 0.12f, p.y + sz * 0.28f),
                              ImVec2(p.x + sz * 0.66f, p.y + sz * 0.76f), col, 2.0f);
            dl->AddTriangleFilled(ImVec2(p.x + sz * 0.66f, cy),
                                  ImVec2(p.x + sz * 0.92f, p.y + sz * 0.30f),
                                  ImVec2(p.x + sz * 0.92f, p.y + sz * 0.74f), col);
            break;
        }
        case NodeIconKind::StaticBody: {
            dl->AddRect(ImVec2(p.x + sz * 0.14f, p.y + sz * 0.20f),
                        ImVec2(p.x + sz * 0.86f, p.y + sz * 0.82f), col, 2.0f, 0, 1.8f);
            dl->AddRectFilled(ImVec2(p.x + sz * 0.18f, p.y + sz * 0.24f),
                              ImVec2(p.x + sz * 0.82f, p.y + sz * 0.42f), col);
            break;
        }
        case NodeIconKind::Collectible: {
            dl->AddQuadFilled(ImVec2(cx, p.y + sz * 0.10f),
                              ImVec2(p.x + sz * 0.88f, cy),
                              ImVec2(cx, p.y + sz * 0.90f),
                              ImVec2(p.x + sz * 0.12f, cy), col);
            break;
        }
        case NodeIconKind::Hazard: {
            dl->AddTriangleFilled(ImVec2(cx, p.y + sz * 0.14f),
                                  ImVec2(p.x + sz * 0.90f, p.y + sz * 0.86f),
                                  ImVec2(p.x + sz * 0.10f, p.y + sz * 0.86f), col);
            break;
        }
        case NodeIconKind::Goal: {
            dl->AddRect(ImVec2(p.x + sz * 0.20f, p.y + sz * 0.14f),
                        ImVec2(p.x + sz * 0.80f, p.y + sz * 0.88f), col, 3.0f, 0, 2.0f);
            dl->AddCircleFilled(ImVec2(cx, cy), sz * 0.16f, col, 10);
            break;
        }
        case NodeIconKind::Sprite: {
            dl->AddRect(ImVec2(p.x + sz * 0.14f, p.y + sz * 0.18f),
                        ImVec2(p.x + sz * 0.86f, p.y + sz * 0.84f), col, 2.0f, 0, 1.6f);
            dl->AddTriangleFilled(ImVec2(p.x + sz * 0.22f, p.y + sz * 0.76f),
                                  ImVec2(p.x + sz * 0.50f, p.y + sz * 0.44f),
                                  ImVec2(p.x + sz * 0.78f, p.y + sz * 0.76f), col);
            break;
        }
        default: {
            dl->AddCircle(ImVec2(cx, cy), sz * 0.30f, col, 12, 1.8f);
            break;
        }
    }
}

static void DrawEyeIcon(ImDrawList* dl, ImVec2 center, float r, bool visible, ImU32 col) {
    if (visible) {
        dl->AddBezierQuadratic(ImVec2(center.x - r, center.y),
                               ImVec2(center.x, center.y - r * 0.85f),
                               ImVec2(center.x + r, center.y), col, 1.4f);
        dl->AddBezierQuadratic(ImVec2(center.x - r, center.y),
                               ImVec2(center.x, center.y + r * 0.85f),
                               ImVec2(center.x + r, center.y), col, 1.4f);
        dl->AddCircleFilled(center, r * 0.34f, col, 10);
    } else {
        dl->AddLine(ImVec2(center.x - r * 0.8f, center.y),
                    ImVec2(center.x + r * 0.8f, center.y), col, 1.5f);
        dl->AddLine(ImVec2(center.x - r * 0.6f, center.y - r * 0.5f),
                    ImVec2(center.x + r * 0.6f, center.y + r * 0.5f), col, 1.4f);
    }
}

static void DrawLockIcon(ImDrawList* dl, ImVec2 center, float r, bool locked, ImU32 col) {
    float bw = r * 1.15f;
    float bh = r * 0.85f;
    dl->AddRectFilled(ImVec2(center.x - bw * 0.5f, center.y - bh * 0.1f),
                      ImVec2(center.x + bw * 0.5f, center.y + bh * 0.75f), col, 1.5f);
    float archOff = locked ? 0.0f : r * 0.25f;
    dl->AddBezierQuadratic(ImVec2(center.x - r * 0.34f, center.y - bh * 0.1f),
                           ImVec2(center.x + archOff, center.y - r * 1.1f),
                           ImVec2(center.x + r * 0.34f + archOff * 0.5f, center.y - bh * 0.1f),
                           col, 1.4f);
}

static void DrawTransportIcon(ImDrawList* dl, ImVec2 center, float r, int kind, ImU32 col) {
    // kind: 0 = Play, 1 = Pause, 2 = Stop
    if (kind == 0) {
        dl->AddTriangleFilled(ImVec2(center.x - r * 0.55f, center.y - r * 0.75f),
                              ImVec2(center.x + r * 0.80f, center.y),
                              ImVec2(center.x - r * 0.55f, center.y + r * 0.75f), col);
    } else if (kind == 1) {
        dl->AddRectFilled(ImVec2(center.x - r * 0.60f, center.y - r * 0.70f),
                          ImVec2(center.x - r * 0.15f, center.y + r * 0.70f), col, 1.0f);
        dl->AddRectFilled(ImVec2(center.x + r * 0.15f, center.y - r * 0.70f),
                          ImVec2(center.x + r * 0.60f, center.y + r * 0.70f), col, 1.0f);
    } else {
        dl->AddRectFilled(ImVec2(center.x - r * 0.62f, center.y - r * 0.62f),
                          ImVec2(center.x + r * 0.62f, center.y + r * 0.62f), col, 1.5f);
    }
}

// ─── Vector2 Colored Axis Dragger Helper ────────────────────────────────────
// Renders Godot 4 style colored X (red) and Y (green) drag boxes
static bool DrawVec2Control(const char* label, core::Vec2& values, float resetValue = 0.0f, float speed = 1.0f,
                            bool* outActivated = nullptr) {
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
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.76f, 0.24f, 0.26f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.88f, 0.32f, 0.34f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.66f, 0.18f, 0.20f, 1.0f));
    if (ImGui::Button("X", ImVec2(badgeW, 22.0f))) {
        if (outActivated) *outActivated = true;
        values.x = resetValue;
        changed = true;
    }
    ImGui::PopStyleColor(3);

    ImGui::SameLine(0.0f, 2.0f);
    ImGui::SetNextItemWidth(itemW);
    if (ImGui::DragFloat("##X", &values.x, speed, 0.0f, 0.0f, "%.1f")) {
        changed = true;
    }
    if (outActivated && ImGui::IsItemActivated()) *outActivated = true;

    ImGui::SameLine(0.0f, spacing);

    // Y Axis Badge & Input
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.22f, 0.64f, 0.34f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.28f, 0.76f, 0.42f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.18f, 0.52f, 0.26f, 1.0f));
    if (ImGui::Button("Y", ImVec2(badgeW, 22.0f))) {
        if (outActivated) *outActivated = true;
        values.y = resetValue;
        changed = true;
    }
    ImGui::PopStyleColor(3);

    ImGui::SameLine(0.0f, 2.0f);
    ImGui::SetNextItemWidth(itemW);
    if (ImGui::DragFloat("##Y", &values.y, speed, 0.0f, 0.0f, "%.1f")) {
        changed = true;
    }
    if (outActivated && ImGui::IsItemActivated()) *outActivated = true;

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

    // Rounding & Spacing (Modern crisp desktop IDE proportions)
    style.WindowRounding    = 0.0f;
    style.ChildRounding     = 6.0f;
    style.FrameRounding     = 4.0f;
    style.PopupRounding     = 6.0f;
    style.ScrollbarRounding = 6.0f;
    style.GrabRounding      = 4.0f;
    style.TabRounding       = 5.0f;

    style.WindowBorderSize  = 1.0f;
    style.ChildBorderSize   = 1.0f;
    style.FrameBorderSize   = 1.0f;
    style.PopupBorderSize   = 1.0f;
    style.TabBorderSize     = 0.0f;

    style.WindowPadding     = ImVec2(8, 7);
    style.FramePadding      = ImVec2(7, 4);
    style.ItemSpacing       = ImVec2(6, 5);
    style.ItemInnerSpacing  = ImVec2(5, 4);
    style.IndentSpacing     = 16.0f;
    style.ScrollbarSize     = 10.0f;
    style.GrabMinSize       = 10.0f;

    // ── AKIRA Dark Obsidian-Slate Palette (#181c23 child, #1f242e panel, #3b9ae1 accent) ──
    ImVec4* c = style.Colors;

    c[ImGuiCol_WindowBg]              = ImVec4(0.122f, 0.141f, 0.176f, 1.00f); // #1f242d
    c[ImGuiCol_ChildBg]               = ImVec4(0.098f, 0.114f, 0.145f, 1.00f); // #191d25
    c[ImGuiCol_PopupBg]               = ImVec4(0.133f, 0.153f, 0.192f, 0.98f);

    c[ImGuiCol_Border]                = ImVec4(0.165f, 0.196f, 0.247f, 0.85f); // #2a323f subtle hairline
    c[ImGuiCol_BorderShadow]          = ImVec4(0.000f, 0.000f, 0.000f, 0.00f);

    c[ImGuiCol_Text]                  = ImVec4(0.902f, 0.922f, 0.949f, 1.00f); // #e6ebf2
    c[ImGuiCol_TextDisabled]          = ImVec4(0.518f, 0.565f, 0.639f, 1.00f); // #8490a3

    c[ImGuiCol_FrameBg]               = ImVec4(0.082f, 0.094f, 0.118f, 1.00f); // #15181e
    c[ImGuiCol_FrameBgHovered]        = ImVec4(0.157f, 0.184f, 0.231f, 1.00f);
    c[ImGuiCol_FrameBgActive]         = ImVec4(0.200f, 0.235f, 0.294f, 1.00f);

    c[ImGuiCol_TitleBg]               = ImVec4(0.098f, 0.114f, 0.141f, 1.00f);
    c[ImGuiCol_TitleBgActive]         = ImVec4(0.118f, 0.137f, 0.173f, 1.00f);
    c[ImGuiCol_TitleBgCollapsed]      = ImVec4(0.090f, 0.102f, 0.125f, 0.85f);
    c[ImGuiCol_MenuBarBg]             = ImVec4(0.094f, 0.110f, 0.137f, 1.00f);

    c[ImGuiCol_ScrollbarBg]           = ImVec4(0.082f, 0.094f, 0.118f, 0.50f);
    c[ImGuiCol_ScrollbarGrab]         = ImVec4(0.220f, 0.259f, 0.322f, 1.00f);
    c[ImGuiCol_ScrollbarGrabHovered]  = ImVec4(0.231f, 0.604f, 0.882f, 1.00f);
    c[ImGuiCol_ScrollbarGrabActive]   = ImVec4(0.298f, 0.690f, 0.961f, 1.00f);

    c[ImGuiCol_CheckMark]             = ImVec4(0.298f, 0.690f, 0.961f, 1.00f);
    c[ImGuiCol_SliderGrab]            = ImVec4(0.231f, 0.604f, 0.882f, 1.00f);
    c[ImGuiCol_SliderGrabActive]      = ImVec4(0.298f, 0.690f, 0.961f, 1.00f);

    c[ImGuiCol_Button]                = ImVec4(0.165f, 0.192f, 0.239f, 1.00f); // #2a313d
    c[ImGuiCol_ButtonHovered]         = ImVec4(0.220f, 0.255f, 0.318f, 1.00f);
    c[ImGuiCol_ButtonActive]          = ImVec4(0.231f, 0.604f, 0.882f, 1.00f);

    c[ImGuiCol_Header]                = ImVec4(0.165f, 0.196f, 0.247f, 1.00f);
    c[ImGuiCol_HeaderHovered]         = ImVec4(0.200f, 0.376f, 0.565f, 0.85f);
    c[ImGuiCol_HeaderActive]          = ImVec4(0.231f, 0.604f, 0.882f, 0.90f);

    c[ImGuiCol_Tab]                   = ImVec4(0.106f, 0.122f, 0.153f, 1.00f);
    c[ImGuiCol_TabHovered]            = ImVec4(0.200f, 0.400f, 0.604f, 1.00f);
    c[ImGuiCol_TabSelected]           = ImVec4(0.153f, 0.275f, 0.424f, 1.00f);
    c[ImGuiCol_TabSelectedOverline]   = ImVec4(0.298f, 0.690f, 0.961f, 1.00f);
    c[ImGuiCol_TabDimmed]             = ImVec4(0.094f, 0.106f, 0.133f, 1.00f);
    c[ImGuiCol_TabDimmedSelected]     = ImVec4(0.129f, 0.216f, 0.322f, 1.00f);

    c[ImGuiCol_Separator]             = ImVec4(0.165f, 0.196f, 0.247f, 0.80f);
    c[ImGuiCol_SeparatorHovered]      = ImVec4(0.231f, 0.604f, 0.882f, 0.85f);
    c[ImGuiCol_SeparatorActive]       = ImVec4(0.298f, 0.690f, 0.961f, 1.00f);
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
        m_textureCache.clear();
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
    m_sceneDirty = true;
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
    m_sceneDirty = true;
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
    m_sceneDirty = true;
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
        m_sceneDirty = false;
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
        m_hiddenEntities.clear();
        m_lockedEntities.clear();
        m_sceneDirty = false;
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

static void ComputeEntityPickBounds(const scene::Entity& entity, core::Vec2& outCenter, core::Vec2& outSize, float minExtent) {
    const auto& tc = entity.GetComponent<scene::TransformComponent>();
    outCenter = tc.position;
    outSize = tc.scale;
    if (entity.HasComponent<scene::BoxCollider2DComponent>()) {
        const auto& bc = entity.GetComponent<scene::BoxCollider2DComponent>();
        outCenter += bc.offset;
        outSize = bc.size;
    }
    if (outSize.x < minExtent) outSize.x = minExtent;
    if (outSize.y < minExtent) outSize.y = minExtent;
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
            m_selectedEntity.IsValid() && m_selectedEntity.HasComponent<scene::TransformComponent>() &&
            !IsEntityLocked(static_cast<uint64_t>(m_selectedEntity.GetUUID()))) {
            const auto& tc = m_selectedEntity.GetComponent<scene::TransformComponent>();
            core::Vec2 center, sz;
            ComputeEntityPickBounds(m_selectedEntity, center, sz, 16.0f);

            if (m_cursorWorldX >= center.x - sz.x * 0.5f - 8.0f &&
                m_cursorWorldX <= center.x + sz.x * 0.5f + 8.0f &&
                m_cursorWorldY >= center.y - sz.y * 0.5f - 8.0f &&
                m_cursorWorldY <= center.y + sz.y * 0.5f + 8.0f) {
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
                uint64_t uid = static_cast<uint64_t>(it->GetUUID());
                if (IsEntityHidden(uid) || IsEntityLocked(uid)) continue;
                if (it->HasComponent<scene::TransformComponent>()) {
                    core::Vec2 center, sz;
                    ComputeEntityPickBounds(*it, center, sz, 16.0f);

                    if (m_cursorWorldX >= center.x - sz.x * 0.5f && m_cursorWorldX <= center.x + sz.x * 0.5f &&
                        m_cursorWorldY >= center.y - sz.y * 0.5f && m_cursorWorldY <= center.y + sz.y * 0.5f) {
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
            m_sceneDirty = true;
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
            if (ImGui::IsKeyPressed(ImGuiKey_D) && m_selectedEntity.IsValid() && !IsPlayMode()) {
                m_selectedEntity = DuplicateEntity(activeScene, m_selectedEntity);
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
    // 1. Atmospheric 960x540 camera safe stage
    constexpr float gW = 960.0f;
    constexpr float gH = 540.0f;

    // Deep slate dusk sky inside the camera frame
    renderer.DrawQuad({0.0f, 0.0f}, {gW, gH}, core::Color4{0.075f, 0.090f, 0.122f, 1.0f});

    // Subtle stratified horizon band & crisp stage floor accent
    renderer.DrawQuad({0.0f, -150.0f}, {gW, 240.0f}, core::Color4{0.090f, 0.110f, 0.150f, 0.85f});
    renderer.DrawQuad({0.0f, -30.0f}, {gW, 1.5f}, core::Color4{0.180f, 0.240f, 0.340f, 0.55f});

    // Subtle ambient star points in upper sky
    core::Color4 starCol{0.78f, 0.86f, 0.96f, 0.36f};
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
    struct DrawItem {
        scene::Entity entity;
        int sortingLayer{0};
    };
    std::vector<DrawItem> drawQueue;
    auto allEntities = activeScene.GetAllEntities();
    drawQueue.reserve(allEntities.size());
    for (auto& entity : allEntities) {
        if (IsEntityHidden(static_cast<uint64_t>(entity.GetUUID()))) continue;
        if (!entity.HasComponent<scene::TransformComponent>()) continue;
        int layer = entity.HasComponent<scene::SpriteRendererComponent>()
                        ? entity.GetComponent<scene::SpriteRendererComponent>().sortingLayer
                        : 0;
        drawQueue.push_back({entity, layer});
    }
    std::stable_sort(drawQueue.begin(), drawQueue.end(), [](const DrawItem& a, const DrawItem& b) {
        return a.sortingLayer < b.sortingLayer;
    });

    for (auto& item : drawQueue) {
        scene::Entity& entity = item.entity;
        const auto& tc = entity.GetComponent<scene::TransformComponent>();
        const std::string& tag = entity.GetTag();

        // 1. HERO CHARACTER (Akira Protagonist Pixel Art Sprite, or assigned custom texture)
        if (tag == "Player") {
            const rhi::Texture2D* tex = &m_heroTexture;
            core::Color4 tint = core::Color4::White();
            if (entity.HasComponent<scene::SpriteRendererComponent>()) {
                const auto& sc = entity.GetComponent<scene::SpriteRendererComponent>();
                tint = sc.color;
                if (const rhi::Texture2D* customTex = ResolveTextureAsset(sc.textureAssetId)) {
                    tex = customTex;
                }
            }
            renderer.DrawSprite(tc.position, tc.scale, *tex, tint, tc.rotation);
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
        if (tag == "Gem" || tag == "CollectibleGem") {
            // Golden diamond body
            renderer.DrawQuad(tc.position, tc.scale, core::Color4{0.95f, 0.82f, 0.18f, 1.0f}, tc.rotation);
            // Inner sparkle facet
            core::Vec2 innerSz = {tc.scale.x * 0.5f, tc.scale.y * 0.5f};
            renderer.DrawQuad(tc.position, innerSz, core::Color4{1.0f, 0.98f, 0.65f, 1.0f}, tc.rotation);
            continue;
        }

        // 5. HAZARD SPIKES (4 Pointy Triangular Chevron Teeth)
        if (tag == "Spikes" || tag == "HazardSpikes") {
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
        if (tag == "Goal" || tag == "GoalExit") {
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

        // 7. General SpriteRenderer Component (Fallback / Custom Textured Sprite)
        if (entity.HasComponent<scene::SpriteRendererComponent>()) {
            const auto& sc = entity.GetComponent<scene::SpriteRendererComponent>();
            if (const rhi::Texture2D* tex = ResolveTextureAsset(sc.textureAssetId)) {
                renderer.DrawSprite(tc.position, tc.scale, *tex, sc.color, tc.rotation);
            } else {
                renderer.DrawQuad(tc.position, tc.scale, sc.color, tc.rotation);
            }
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

        // Origin Axes (X: Red, Y: Green — subtle so sprites remain crisp)
        renderer.DrawQuad({0.0f, 0.0f}, {4096.0f, 1.2f}, core::Color4{0.75f, 0.25f, 0.25f, 0.30f});
        renderer.DrawQuad({0.0f, 0.0f}, {1.2f, 4096.0f}, core::Color4{0.25f, 0.75f, 0.35f, 0.30f});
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
        core::Vec2 boxCenter, sz;
        ComputeEntityPickBounds(m_selectedEntity, boxCenter, sz, 12.0f);

        constexpr float t = 2.0f;
        core::Color4 selCol{0.28f, 0.65f, 0.95f, 1.0f}; // Godot accent selection blue

        // Bounding box outline
        renderer.DrawQuad({boxCenter.x, boxCenter.y + sz.y * 0.5f}, {sz.x + t, t}, selCol);
        renderer.DrawQuad({boxCenter.x, boxCenter.y - sz.y * 0.5f}, {sz.x + t, t}, selCol);
        renderer.DrawQuad({boxCenter.x - sz.x * 0.5f, boxCenter.y}, {t, sz.y + t}, selCol);
        renderer.DrawQuad({boxCenter.x + sz.x * 0.5f, boxCenter.y}, {t, sz.y + t}, selCol);

        // 4 Corner resize handles
        constexpr float h = 6.0f;
        core::Color4 hCol{1.0f, 1.0f, 1.0f, 1.0f};
        renderer.DrawQuad({boxCenter.x - sz.x * 0.5f, boxCenter.y + sz.y * 0.5f}, {h, h}, hCol);
        renderer.DrawQuad({boxCenter.x + sz.x * 0.5f, boxCenter.y + sz.y * 0.5f}, {h, h}, hCol);
        renderer.DrawQuad({boxCenter.x - sz.x * 0.5f, boxCenter.y - sz.y * 0.5f}, {h, h}, hCol);
        renderer.DrawQuad({boxCenter.x + sz.x * 0.5f, boxCenter.y - sz.y * 0.5f}, {h, h}, hCol);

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

scene::Entity EditorLayer::DuplicateEntity(scene::Scene& activeScene, scene::Entity source) {
    if (!source.IsValid()) return {};
    PushUndoSnapshot(activeScene);
    scene::Entity copy = activeScene.CreateEntity(source.GetTag() + "_Copy");
    if (source.HasComponent<scene::TransformComponent>())
        copy.GetComponent<scene::TransformComponent>() = source.GetComponent<scene::TransformComponent>();
    if (source.HasComponent<scene::SpriteRendererComponent>())
        copy.AddComponent<scene::SpriteRendererComponent>() = source.GetComponent<scene::SpriteRendererComponent>();
    if (source.HasComponent<scene::Camera2DComponent>())
        copy.AddComponent<scene::Camera2DComponent>() = source.GetComponent<scene::Camera2DComponent>();
    if (source.HasComponent<scene::Rigidbody2DComponent>())
        copy.AddComponent<scene::Rigidbody2DComponent>() = source.GetComponent<scene::Rigidbody2DComponent>();
    if (source.HasComponent<scene::BoxCollider2DComponent>())
        copy.AddComponent<scene::BoxCollider2DComponent>() = source.GetComponent<scene::BoxCollider2DComponent>();
    if (source.HasComponent<scene::ScriptComponent>())
        copy.AddComponent<scene::ScriptComponent>() = source.GetComponent<scene::ScriptComponent>();
    if (source.HasComponent<scene::AudioSourceComponent>())
        copy.AddComponent<scene::AudioSourceComponent>() = source.GetComponent<scene::AudioSourceComponent>();
    if (source.HasComponent<scene::AnimationPlayerComponent>())
        copy.AddComponent<scene::AnimationPlayerComponent>() = source.GetComponent<scene::AnimationPlayerComponent>();
    return copy;
}

const rhi::Texture2D* EditorLayer::ResolveTextureAsset(const std::string& textureAssetId) {
    if (textureAssetId.empty()) return nullptr;

    auto it = m_textureCache.find(textureAssetId);
    if (it != m_textureCache.end()) {
        return it->second.IsValid() ? &it->second : nullptr;
    }

    std::filesystem::path candidate = m_projectRoot / textureAssetId;
    if (!std::filesystem::exists(candidate)) {
        candidate = m_projectRoot / "Assets" / textureAssetId;
    }
    if (!std::filesystem::exists(candidate)) {
        candidate = std::filesystem::path(textureAssetId);
    }

    if (!std::filesystem::exists(candidate)) {
        return nullptr;
    }

    rhi::Texture2D tex;
    if (!tex.LoadFromBmpFile(candidate, rhi::TextureFilter::Nearest)) {
        return nullptr;
    }

    auto [inserted, _] = m_textureCache.emplace(textureAssetId, std::move(tex));
    return &inserted->second;
}

const char* EditorLayer::GetEntityIcon(scene::Entity& entity) {
    if (!entity.IsValid()) return "[o]";
    const auto& tag = entity.GetTag();
    if (tag == "Player")                                       return "[CHR]";
    if (tag == "MainCamera")                                   return "[CAM]";
    if (tag == "Ground" || tag.find("Platform") != std::string::npos) return "[GEO]";
    if (tag == "Gem" || tag.find("Collect") != std::string::npos)    return "[GEM]";
    if (tag == "Spikes" || tag.find("Hazard") != std::string::npos)  return "[HAZ]";
    if (tag == "Goal" || tag == "GoalExit")                   return "[END]";
    if (entity.HasComponent<scene::SpriteRendererComponent>())return "[SPR]";
    return "[OBJ]";
}

// ─── MAIN RENDER ─────────────────────────────────────────────────────────────

void EditorLayer::RenderUI(scene::Scene& activeScene, renderer::SpriteRenderer& renderer, float dt) {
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
    float activeBottomH = GetBottomPanelHeight();

    // Clamp dock dimensions safely to window bounds
    m_leftPanelWidth = std::clamp(m_leftPanelWidth, 190.0f, std::max(210.0f, winW - m_rightPanelWidth - 240.0f));
    m_rightPanelWidth = std::clamp(m_rightPanelWidth, 240.0f, std::max(250.0f, winW - m_leftPanelWidth - 240.0f));

    float contentH = winH - topOffset - statusBarH;
    m_bottomPanelHeight = std::clamp(m_bottomPanelHeight, 120.0f, std::max(140.0f, contentH - toolstripH - 120.0f));
    activeBottomH = GetBottomPanelHeight();

    float viewportH = contentH - activeBottomH - toolstripH;
    if (viewportH < 100.0f) viewportH = 100.0f;
    float viewportW = winW - m_leftPanelWidth - m_rightPanelWidth;
    if (viewportW < 100.0f) viewportW = 100.0f;

    if (m_currentWorkspace == WorkspaceMode::TwoD) {
        // ── 1. Viewport Toolstrip (Sub-bar directly above 2D Canvas) ──
        RenderViewportToolstrip(activeScene, m_leftPanelWidth, topOffset, viewportW);

        // ── 2. Left Column: Canonical Godot 4 Split Docks ──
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
        ImGui::SetNextWindowSize(ImVec2(viewportW, activeBottomH));
        RenderBottomPanel(activeScene);

        // ── Godot-style Dock Splitters (Left, Right, Bottom) ──
        ImGui::SetNextWindowPos(ImVec2(0, 0));
        ImGui::SetNextWindowSize(ImVec2(winW, winH));
        ImGuiWindowFlags splitFlags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
                                      ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoScrollbar |
                                      ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBackground |
                                      ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoNav;
        if (ImGui::Begin("##DockSplitters", nullptr, splitFlags)) {
            ImDrawList* dl = ImGui::GetWindowDrawList();

            // Left vertical splitter
            ImGui::SetCursorScreenPos(ImVec2(m_leftPanelWidth - 3.0f, topOffset));
            ImGui::InvisibleButton("##LeftSplit", ImVec2(6.0f, contentH));
            if (ImGui::IsItemHovered() || ImGui::IsItemActive()) {
                ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
                dl->AddLine(ImVec2(m_leftPanelWidth, topOffset), ImVec2(m_leftPanelWidth, topOffset + contentH),
                            IM_COL32(71, 140, 191, 220), 2.0f);
            }
            if (ImGui::IsItemActive()) {
                m_leftPanelWidth = std::clamp(m_leftPanelWidth + io.MouseDelta.x, 190.0f, winW - m_rightPanelWidth - 240.0f);
            }

            // Right vertical splitter
            float rightEdge = winW - m_rightPanelWidth;
            ImGui::SetCursorScreenPos(ImVec2(rightEdge - 3.0f, topOffset));
            ImGui::InvisibleButton("##RightSplit", ImVec2(6.0f, contentH));
            if (ImGui::IsItemHovered() || ImGui::IsItemActive()) {
                ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
                dl->AddLine(ImVec2(rightEdge, topOffset), ImVec2(rightEdge, topOffset + contentH),
                            IM_COL32(71, 140, 191, 220), 2.0f);
            }
            if (ImGui::IsItemActive()) {
                m_rightPanelWidth = std::clamp(m_rightPanelWidth - io.MouseDelta.x, 240.0f, winW - m_leftPanelWidth - 240.0f);
            }

            // Bottom horizontal splitter (when expanded)
            if (!m_bottomCollapsed) {
                float bottomTop = topOffset + toolstripH + viewportH;
                ImGui::SetCursorScreenPos(ImVec2(m_leftPanelWidth + 4.0f, bottomTop - 3.0f));
                ImGui::InvisibleButton("##BottomSplit", ImVec2(std::max(20.0f, viewportW - 8.0f), 6.0f));
                if (ImGui::IsItemHovered() || ImGui::IsItemActive()) {
                    ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeNS);
                    dl->AddLine(ImVec2(m_leftPanelWidth, bottomTop), ImVec2(m_leftPanelWidth + viewportW, bottomTop),
                                IM_COL32(71, 140, 191, 220), 2.0f);
                }
                if (ImGui::IsItemActive()) {
                    m_bottomPanelHeight = std::clamp(m_bottomPanelHeight - io.MouseDelta.y, 120.0f, contentH - toolstripH - 120.0f);
                }
            }

            // ── 2D Viewport Canvas Border & Selection HUD Pill ──
            float vpMinX = m_leftPanelWidth;
            float vpMinY = topOffset + toolstripH;
            float vpMaxX = vpMinX + viewportW;
            float vpMaxY = vpMinY + viewportH;

            if (m_simState != SimulationState::Edit) {
                ImU32 simBorderCol = (m_simState == SimulationState::Play)
                    ? IM_COL32(60, 215, 115, 215)
                    : IM_COL32(240, 185, 50, 215);
                dl->AddRect(ImVec2(vpMinX + 1.0f, vpMinY + 1.0f), ImVec2(vpMaxX - 1.0f, vpMaxY - 1.0f),
                            simBorderCol, 0.0f, 0, 2.0f);

                const char* badgeTxt = (m_simState == SimulationState::Play) ? "PLAYING" : "PAUSED";
                ImVec2 txtSz = ImGui::CalcTextSize(badgeTxt);
                ImVec2 bMax(vpMaxX - 10.0f, vpMinY + 30.0f);
                ImVec2 bMin(bMax.x - txtSz.x - 22.0f, vpMinY + 8.0f);
                dl->AddRectFilled(bMin, bMax, IM_COL32(18, 22, 28, 215), 4.0f);
                dl->AddRect(bMin, bMax, simBorderCol, 4.0f);
                dl->AddCircleFilled(ImVec2(bMin.x + 9.0f, (bMin.y + bMax.y) * 0.5f), 3.5f, simBorderCol, 10);
                dl->AddText(ImVec2(bMin.x + 17.0f, bMin.y + 3.0f), IM_COL32(235, 242, 250, 255), badgeTxt);
            } else if (m_selectedEntity.IsValid() && m_selectedEntity.HasComponent<scene::TransformComponent>()) {
                const auto& selTc = m_selectedEntity.GetComponent<scene::TransformComponent>();
                char hudBuf[128]{};
                std::snprintf(hudBuf, sizeof(hudBuf), "%s  |  Pos: (%.0f, %.0f)  |  Size: %.0fx%.0f",
                              m_selectedEntity.GetTag().c_str(),
                              selTc.position.x, selTc.position.y,
                              selTc.scale.x, selTc.scale.y);
                ImVec2 txtSz = ImGui::CalcTextSize(hudBuf);
                ImVec2 pMin(vpMinX + 10.0f, vpMaxY - 28.0f);
                ImVec2 pMax(pMin.x + txtSz.x + 16.0f, vpMaxY - 6.0f);
                if (pMax.x < vpMaxX - 10.0f) {
                    dl->AddRectFilled(pMin, pMax, IM_COL32(20, 24, 31, 210), 4.0f);
                    dl->AddRect(pMin, pMax, IM_COL32(60, 125, 185, 165), 4.0f);
                    dl->AddText(ImVec2(pMin.x + 8.0f, pMin.y + 3.0f), IM_COL32(215, 226, 240, 245), hudBuf);
                }
            }

            ImGui::End();
        }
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
        int zoomPct = static_cast<int>(std::round(m_cameraZoom * 100.0f));
        ImGui::Text("  AKIRA Engine v0.1.0  |  OpenGL 3.3 Core  |  Entities: %d  |  Draws: %u  |  FPS: %.0f  |  RAM: %.1f MB  |  Zoom: %d%%  |  Camera: (%.0f, %.0f)  |  Cursor: (%.0f, %.0f)",
            static_cast<int>(activeScene.GetEntityCount()), renderer.GetDrawCallCount(), m_fps, m_ramMB, zoomPct, m_cameraPosition.x, m_cameraPosition.y, m_cursorWorldX, m_cursorWorldY);
        ImGui::End();
    }
    ImGui::PopStyleColor();
}

// ─── Menu Bar ────────────────────────────────────────────────────────────────

void EditorLayer::RenderMenuBar(scene::Scene& activeScene) {
    bool openNewProjectModal = false;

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
            if (ImGui::MenuItem("New Project...", nullptr, false, !IsPlayMode())) {
                openNewProjectModal = true;
            }
            if (ImGui::BeginMenu("Open Project", !IsPlayMode())) {
                core::AssetManager::EnsureProjectRootWorkingDir();
                std::error_code ec;
                if (std::filesystem::exists("projects", ec)) {
                    for (const auto& dir : std::filesystem::directory_iterator("projects", ec)) {
                        if (!dir.is_directory()) continue;
                        std::string pName = dir.path().filename().string();
                        bool isCur = (m_projectRoot == dir.path() || m_projectRoot.filename() == pName);
                        if (ImGui::MenuItem(pName.c_str(), nullptr, isCur)) {
                            m_projectRoot = dir.path();
                            m_textureCache.clear();
                            RefreshProjectFiles();
                            std::filesystem::path targetScene = m_projectRoot / "Scenes" / "FirstSteps.scene";
                            if (!std::filesystem::exists(targetScene)) {
                                for (const auto& f : m_projectFiles) {
                                    if (f.extension == ".scene") { targetScene = f.fullPath; break; }
                                }
                            }
                            if (std::filesystem::exists(targetScene)) {
                                LoadSceneFromPath(activeScene, targetScene);
                            }
                            PushLog("Switched project to: " + m_projectRoot.generic_string(), 0);
                        }
                    }
                }
                ImGui::EndMenu();
            }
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
                std::string projFolder = m_projectRoot.filename().string();
                if (projFolder.empty()) projFolder = "FirstSteps";
                core::ExportConfig cfg;
                cfg.gameTitle = (projFolder == "FirstSteps") ? "First Steps" : projFolder;
                cfg.projectPath = m_projectRoot;
                cfg.outputDir = std::filesystem::path("exports") / (projFolder + "_Windows");
                cfg.runtimeExecutablePath = "build/bin/AkiraVerticalSlice.exe";
                std::error_code relEc;
                auto relScene = std::filesystem::relative(m_activeScenePath, m_projectRoot, relEc);
                if (!relEc && !relScene.empty()) {
                    cfg.startSceneRelative = relScene.generic_string();
                }
                if (core::ProjectExporter::ExportWindowsBuild(cfg)) {
                    PushLog("Standalone Windows build exported to " + cfg.outputDir.generic_string() + "/", 0);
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
            ImGui::Separator();
            float masterVolume = akira::audio::AudioEngine::GetMasterVolume();
            ImGui::SetNextItemWidth(140.0f);
            if (ImGui::SliderFloat("Master Volume", &masterVolume, 0.0f, 1.0f, "%.2f")) {
                akira::audio::AudioEngine::SetMasterVolume(masterVolume);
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

    if (openNewProjectModal) {
        ImGui::OpenPopup("New AKIRA Project");
        ImVec2 center(ImGui::GetIO().DisplaySize.x * 0.5f, ImGui::GetIO().DisplaySize.y * 0.5f);
        ImGui::SetNextWindowPos(center, ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    }

    if (ImGui::BeginPopupModal("New AKIRA Project", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::Text("Create a new AKIRA 2D project workspace");
        ImGui::Separator();
        ImGui::InputText("Project Name", m_newProjectName, sizeof(m_newProjectName));

        std::string sanitized;
        for (size_t i = 0; i < sizeof(m_newProjectName) && m_newProjectName[i] != '\0'; ++i) {
            unsigned char ch = static_cast<unsigned char>(m_newProjectName[i]);
            if (std::isalnum(ch) || ch == '_' || ch == '-') {
                sanitized.push_back(static_cast<char>(ch));
            } else if (ch == ' ') {
                sanitized.push_back('_');
            }
        }
        while (!sanitized.empty() && sanitized.front() == '_') sanitized.erase(sanitized.begin());
        while (!sanitized.empty() && sanitized.back() == '_') sanitized.pop_back();

        ImGui::TextDisabled("Location: projects/%s", sanitized.empty() ? "<invalid>" : sanitized.c_str());
        ImGui::Spacing();

        ImGui::BeginDisabled(sanitized.empty());
        if (ImGui::Button("Create", ImVec2(110.0f, 0.0f))) {
            core::AssetManager::EnsureProjectRootWorkingDir();
            std::filesystem::path projDir = std::filesystem::path("projects") / sanitized;
            core::AssetManager assetMgr(projDir);
            assetMgr.CreateProjectStructure();
            m_academy.GenerateFirstStepsCapstone(projDir);
            assetMgr.RefreshRegistry();
            assetMgr.SaveManifest();

            m_projectRoot = projDir;
            LoadSceneFromPath(activeScene, projDir / "Scenes/FirstSteps.scene");
            if (std::filesystem::exists(projDir / "Scripts/PlayerController.hpp")) {
                OpenFileInScriptWorkspace(projDir / "Scripts/PlayerController.hpp");
            }
            RefreshProjectFiles();
            PushLog("Created new project: " + projDir.generic_string(), 0);
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndDisabled();

        ImGui::SameLine();
        if (ImGui::Button("Cancel", ImVec2(110.0f, 0.0f))) {
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
}

// ─── Main Toolbar ────────────────────────────────────────────────────────────

void EditorLayer::RenderToolbar(scene::Scene& activeScene) {
    ImGui::SetNextWindowPos(ImVec2(0, 24));
    ImGui::SetNextWindowSize(ImVec2(ImGui::GetIO().DisplaySize.x, 36));
    ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                             ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoSavedSettings;

    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.098f, 0.114f, 0.141f, 1.00f));
    if (ImGui::Begin("##Toolbar", nullptr, flags)) {
        float toolbarW = ImGui::GetIO().DisplaySize.x;

        // Workspace Mode Switcher (2D | Script | Academy with bottom accent line)
        ImVec4 activeTabCol = ImVec4(0.165f, 0.265f, 0.390f, 1.0f);
        ImVec4 inActiveTabCol = ImVec4(0.129f, 0.149f, 0.184f, 1.0f);
        ImDrawList* tbDl = ImGui::GetWindowDrawList();

        auto wsButton = [&](const char* label, WorkspaceMode mode, float width) {
            bool isAct = (m_currentWorkspace == mode);
            ImGui::PushStyleColor(ImGuiCol_Button, isAct ? activeTabCol : inActiveTabCol);
            if (ImGui::Button(label, ImVec2(width, 22))) m_currentWorkspace = mode;
            if (isAct) {
                ImVec2 bMin = ImGui::GetItemRectMin();
                ImVec2 bMax = ImGui::GetItemRectMax();
                tbDl->AddLine(ImVec2(bMin.x + 2.0f, bMax.y - 1.0f), ImVec2(bMax.x - 2.0f, bMax.y - 1.0f),
                              IM_COL32(76, 176, 245, 255), 2.0f);
            }
            ImGui::PopStyleColor();
        };

        wsButton("2D", WorkspaceMode::TwoD, 48);
        ImGui::SameLine();
        wsButton("Script", WorkspaceMode::Script, 60);
        ImGui::SameLine();
        wsButton("Academy", WorkspaceMode::Academy, 72);

        ImGui::SameLine();
        ImGui::TextDisabled("|");
        ImGui::SameLine();

        // Global History Controls (freed from 2D viewport toolstrip)
        ImGui::BeginDisabled(!CanUndo() || IsPlayMode());
        if (ImGui::Button("Undo", ImVec2(48, 22))) Undo(activeScene);
        ImGui::EndDisabled();
        ImGui::SameLine();
        ImGui::BeginDisabled(!CanRedo() || IsPlayMode());
        if (ImGui::Button("Redo", ImVec2(48, 22))) Redo(activeScene);
        ImGui::EndDisabled();

        // ── Center-aligned Play / Pause / Stop Simulation Controls ──
        float leftEnd = ImGui::GetItemRectMax().x - ImGui::GetWindowPos().x;
        float centerGroupW = (m_simState == SimulationState::Edit) ? 88.0f : 186.0f;
        float centerX = std::max(leftEnd + 16.0f, (toolbarW - centerGroupW) * 0.5f);
        ImGui::SameLine(centerX);

        if (m_simState == SimulationState::Edit) {
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.15f, 0.49f, 0.29f, 1.0f));
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.20f, 0.60f, 0.36f, 1.0f));
            if (ImGui::Button("   PLAY", ImVec2(88, 22))) {
                StartPlayMode(activeScene);
            }
            ImVec2 rMin = ImGui::GetItemRectMin();
            DrawTransportIcon(tbDl, ImVec2(rMin.x + 16.0f, rMin.y + 11.0f), 5.5f, 0, IM_COL32(235, 250, 240, 255));
            ImGui::PopStyleColor(2);
        } else {
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.70f, 0.22f, 0.24f, 1.0f));
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.84f, 0.28f, 0.30f, 1.0f));
            if (ImGui::Button("   STOP", ImVec2(86, 22))) {
                StopPlayMode(activeScene);
            }
            ImVec2 rMin = ImGui::GetItemRectMin();
            DrawTransportIcon(tbDl, ImVec2(rMin.x + 16.0f, rMin.y + 11.0f), 5.0f, 2, IM_COL32(255, 235, 235, 255));
            ImGui::PopStyleColor(2);
        }

        if (m_simState == SimulationState::Play) {
            ImGui::SameLine();
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.66f, 0.52f, 0.16f, 1.0f));
            if (ImGui::Button("   PAUSE", ImVec2(92, 22))) {
                m_simState = SimulationState::Paused;
                PushLog("Simulation paused", 0);
            }
            ImVec2 rMin = ImGui::GetItemRectMin();
            DrawTransportIcon(tbDl, ImVec2(rMin.x + 16.0f, rMin.y + 11.0f), 5.0f, 1, IM_COL32(255, 248, 220, 255));
            ImGui::PopStyleColor();
        } else if (m_simState == SimulationState::Paused) {
            ImGui::SameLine();
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.24f, 0.48f, 0.72f, 1.0f));
            if (ImGui::Button("   RESUME", ImVec2(94, 22))) {
                m_simState = SimulationState::Play;
                PushLog("Simulation resumed", 0);
            }
            ImVec2 rMin = ImGui::GetItemRectMin();
            DrawTransportIcon(tbDl, ImVec2(rMin.x + 16.0f, rMin.y + 11.0f), 5.5f, 0, IM_COL32(235, 245, 255, 255));
            ImGui::PopStyleColor();
        }

        // ── Right-aligned Status Pill & Project Tag ──
        std::string projectLabel = m_projectRoot.filename().string();
        if (projectLabel.empty()) {
            projectLabel = m_projectRoot.parent_path().filename().string();
        }
        if (projectLabel.empty()) {
            projectLabel = "AKIRA";
        }

        char statusBuf[48]{};
        ImVec4 statusCol = ImVec4(0.62f, 0.69f, 0.78f, 1.0f);
        ImU32 dotCol = IM_COL32(95, 175, 240, 255);
        if (m_simState == SimulationState::Play) {
            std::snprintf(statusBuf, sizeof(statusBuf), "RUNNING %.0f FPS", m_fps);
            statusCol = ImVec4(0.42f, 0.88f, 0.52f, 1.0f);
            dotCol = IM_COL32(90, 225, 125, 255);
        } else if (m_simState == SimulationState::Paused) {
            std::snprintf(statusBuf, sizeof(statusBuf), "PAUSED");
            statusCol = ImVec4(0.95f, 0.75f, 0.25f, 1.0f);
            dotCol = IM_COL32(245, 190, 65, 255);
        } else {
            std::snprintf(statusBuf, sizeof(statusBuf), "EDIT MODE");
        }

        float statusTextW = ImGui::CalcTextSize(statusBuf).x;
        float projTextW = ImGui::CalcTextSize(projectLabel.c_str()).x;
        float rightClusterW = 14.0f + statusTextW + 18.0f + projTextW + 14.0f;
        float rightX = std::max(centerX + centerGroupW + 16.0f, toolbarW - rightClusterW);
        ImGui::SameLine(rightX);

        ImVec2 dotCenter = ImGui::GetCursorScreenPos();
        dotCenter.x += 5.0f;
        dotCenter.y += 11.0f;
        tbDl->AddCircleFilled(dotCenter, 4.0f, dotCol, 12);
        ImGui::Dummy(ImVec2(12.0f, 20.0f));
        ImGui::SameLine(0.0f, 2.0f);

        ImGui::PushStyleColor(ImGuiCol_Text, statusCol);
        ImGui::TextUnformatted(statusBuf);
        ImGui::PopStyleColor();
        ImGui::SameLine();
        ImGui::TextDisabled("| %s", projectLabel.c_str());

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

    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.106f, 0.122f, 0.153f, 1.00f));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(4.0f, 4.0f));
    if (ImGui::Begin("##ViewportToolstrip", nullptr, flags)) {
        ImVec4 activeCol = ImVec4(0.231f, 0.604f, 0.882f, 0.85f);
        ImVec4 idleCol = ImVec4(0.157f, 0.180f, 0.224f, 1.0f);

        // Active scene tab pill
        std::string sceneTitle = m_activeScenePath.filename().string();
        if (sceneTitle.empty()) sceneTitle = "Untitled.scene";
        if (m_sceneDirty) sceneTitle += " *";
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.153f, 0.255f, 0.376f, 1.0f));
        if (ImGui::SmallButton(sceneTitle.c_str())) {
            SaveActiveScene(activeScene);
        }
        ImGui::PopStyleColor();
        ImGui::SameLine();
        ImGui::TextDisabled("|");
        ImGui::SameLine();

        auto toolBtn = [&](const char* label, TransformTool tool, float w) {
            ImGui::PushStyleColor(ImGuiCol_Button, m_transformTool == tool ? activeCol : idleCol);
            if (ImGui::Button(label, ImVec2(w, 20))) m_transformTool = tool;
            ImGui::PopStyleColor();
        };

        toolBtn("Select", TransformTool::Select, 48);
        ImGui::SameLine();
        toolBtn("Move", TransformTool::Move, 44);
        ImGui::SameLine();
        toolBtn("Rotate", TransformTool::Rotate, 50);
        ImGui::SameLine();
        toolBtn("Scale", TransformTool::Scale, 44);

        ImGui::SameLine();
        ImGui::TextDisabled("|");
        ImGui::SameLine();

        ImGui::PushStyleColor(ImGuiCol_Button, m_showGrid ? activeCol : idleCol);
        if (ImGui::SmallButton("Grid")) m_showGrid = !m_showGrid;
        ImGui::PopStyleColor();
        ImGui::SameLine();

        ImGui::PushStyleColor(ImGuiCol_Button, m_snapEnabled ? activeCol : idleCol);
        if (ImGui::SmallButton("Snap")) m_snapEnabled = !m_snapEnabled;
        ImGui::PopStyleColor();
        ImGui::SameLine();

        ImGui::PushStyleColor(ImGuiCol_Button, m_showColliders ? activeCol : idleCol);
        if (ImGui::SmallButton("Coll")) m_showColliders = !m_showColliders;
        ImGui::PopStyleColor();
        ImGui::SameLine();

        ImGui::PushStyleColor(ImGuiCol_Button, m_showSafeFrame ? activeCol : idleCol);
        if (ImGui::SmallButton("Frame")) m_showSafeFrame = !m_showSafeFrame;
        ImGui::PopStyleColor();

        // Right-aligned Zoom Pill (- <pct%> +) with overlap guard
        char zoomBuf[24]{};
        std::snprintf(zoomBuf, sizeof(zoomBuf), "%d%%", static_cast<int>(std::round(m_cameraZoom * 100.0f)));
        float zoomClusterW = 20.0f + ImGui::CalcTextSize(zoomBuf).x + 14.0f + 20.0f + 20.0f;
        float usedX = ImGui::GetItemRectMax().x - ImGui::GetWindowPos().x;
        if (usedX + 10.0f < width - zoomClusterW) {
            ImGui::SameLine(width - zoomClusterW);
            if (ImGui::SmallButton("-")) m_cameraZoom = std::clamp(m_cameraZoom - 0.15f, 0.15f, 8.0f);
            ImGui::SameLine(0.0f, 3.0f);
            if (ImGui::SmallButton(zoomBuf)) ResetCamera();
            ImGui::SameLine(0.0f, 3.0f);
            if (ImGui::SmallButton("+")) m_cameraZoom = std::clamp(m_cameraZoom + 0.15f, 0.15f, 8.0f);
        }

        ImGui::End();
    }
    ImGui::PopStyleVar();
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
        if (ImGui::MenuItem("Empty Node2D")) {
            PushUndoSnapshot(activeScene);
            auto e = activeScene.CreateEntity("New Node");
            e.GetComponent<scene::TransformComponent>().scale = {32.0f, 32.0f};
            m_selectedEntity = e;
        }
        if (ImGui::MenuItem("Sprite2D")) {
            PushUndoSnapshot(activeScene);
            auto e = activeScene.CreateEntity("Sprite");
            e.GetComponent<scene::TransformComponent>().scale = {48.0f, 48.0f};
            e.AddComponent<scene::SpriteRendererComponent>(core::Color4::White());
            m_selectedEntity = e;
        }
        if (ImGui::MenuItem("Camera2D")) {
            PushUndoSnapshot(activeScene);
            auto e = activeScene.CreateEntity("MainCamera");
            e.GetComponent<scene::TransformComponent>().scale = {32.0f, 32.0f};
            e.AddComponent<scene::Camera2DComponent>(1.0f, true);
            m_selectedEntity = e;
        }
        ImGui::Separator();
        if (ImGui::MenuItem("StaticBody2D (Platform)")) {
            PushUndoSnapshot(activeScene);
            auto e = activeScene.CreateEntity("Platform");
            e.GetComponent<scene::TransformComponent>().scale = {200.0f, 32.0f};
            e.AddComponent<scene::SpriteRendererComponent>(core::Color4{0.25f, 0.55f, 0.35f, 1.0f});
            e.AddComponent<scene::Rigidbody2DComponent>(scene::RigidbodyType::Static);
            e.AddComponent<scene::BoxCollider2DComponent>(core::Vec2{200.0f, 32.0f});
            m_selectedEntity = e;
        }
        if (ImGui::MenuItem("Area2D (Gem Trigger)")) {
            PushUndoSnapshot(activeScene);
            auto e = activeScene.CreateEntity("Gem");
            e.GetComponent<scene::TransformComponent>().scale = {24.0f, 24.0f};
            e.AddComponent<scene::SpriteRendererComponent>(core::Color4{1.0f, 0.85f, 0.1f, 1.0f});
            auto& bc = e.AddComponent<scene::BoxCollider2DComponent>(core::Vec2{24.0f, 24.0f});
            bc.isTrigger = true;
            m_selectedEntity = e;
        }
        if (ImGui::MenuItem("Area2D (Hazard Spikes)")) {
            PushUndoSnapshot(activeScene);
            auto e = activeScene.CreateEntity("Spikes");
            e.GetComponent<scene::TransformComponent>().scale = {48.0f, 16.0f};
            e.AddComponent<scene::SpriteRendererComponent>(core::Color4{0.9f, 0.2f, 0.2f, 1.0f});
            auto& bc = e.AddComponent<scene::BoxCollider2DComponent>(core::Vec2{48.0f, 16.0f});
            bc.isTrigger = true;
            m_selectedEntity = e;
        }
        if (ImGui::MenuItem("Area2D (Goal Portal)")) {
            PushUndoSnapshot(activeScene);
            auto e = activeScene.CreateEntity("Goal");
            e.GetComponent<scene::TransformComponent>().scale = {40.0f, 64.0f};
            e.AddComponent<scene::SpriteRendererComponent>(core::Color4{0.35f, 0.82f, 0.95f, 1.0f});
            auto& bc = e.AddComponent<scene::BoxCollider2DComponent>(core::Vec2{40.0f, 64.0f});
            bc.isTrigger = true;
            m_selectedEntity = e;
        }
        if (ImGui::MenuItem("AudioSource")) {
            PushUndoSnapshot(activeScene);
            auto e = activeScene.CreateEntity("AudioPlayer");
            e.GetComponent<scene::TransformComponent>().scale = {24.0f, 24.0f};
            e.AddComponent<scene::AudioSourceComponent>(0, false);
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
        uint64_t entityUid = static_cast<uint64_t>(entity.GetUUID());
        bool isHidden = IsEntityHidden(entityUid);
        bool isLocked = IsEntityLocked(entityUid);

        ImGui::PushID(static_cast<int>(entityUid & 0xFFFFFFFFULL));
        ImGui::PushID(static_cast<int>((entityUid >> 32) & 0xFFFFFFFFULL));

        // Godot Node Vector Icon
        NodeIconKind kind = ClassifyEntityIcon(entity);
        ImU32 iconCol = GetNodeIconColor(kind);
        if (isHidden) {
            iconCol = IM_COL32(105, 112, 125, 160);
        }
        ImVec2 iconPos = ImGui::GetCursorScreenPos();
        DrawGodotNodeIcon(ImGui::GetWindowDrawList(), ImVec2(iconPos.x, iconPos.y + 1.0f), 15.0f, kind, iconCol);
        ImGui::Dummy(ImVec2(18.0f, 17.0f));
        ImGui::SameLine(0.0f, 4.0f);

        // Godot Node Class Type Suffix
        const char* typeBadge = "";
        if (tag == "Player") typeBadge = " (CharacterBody2D)";
        else if (tag == "Ground" || tag.find("Platform") != std::string::npos) typeBadge = " (StaticBody2D)";
        else if (tag == "Gem" || tag == "CollectibleGem" || tag == "Spikes" || tag == "HazardSpikes" || tag == "Goal" || tag == "GoalExit") typeBadge = " (Area2D)";
        else if (tag == "MainCamera") typeBadge = " (Camera2D)";
        else if (entity.HasComponent<scene::SpriteRendererComponent>()) typeBadge = " (Sprite2D)";

        std::string fullLabel = tag + typeBadge;
        float itemW = std::max(60.0f, ImGui::GetContentRegionAvail().x - 42.0f);
        if (isHidden) ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.50f, 0.54f, 0.60f, 0.70f));
        if (ImGui::Selectable(fullLabel.c_str(), isSelected, ImGuiSelectableFlags_None, ImVec2(itemW, 0))) {
            m_selectedEntity = entity;
        }
        if (isHidden) ImGui::PopStyleColor();

        // Context Menu on Right Click (attached to Selectable!)
        if (ImGui::BeginPopupContextItem()) {
            m_selectedEntity = entity;
            if (ImGui::MenuItem("Focus Viewport (F)")) {
                if (entity.HasComponent<scene::TransformComponent>())
                    m_cameraPosition = entity.GetComponent<scene::TransformComponent>().position;
            }
            if (ImGui::MenuItem("Duplicate (Ctrl+D)")) {
                m_selectedEntity = DuplicateEntity(activeScene, entity);
            }
            if (ImGui::MenuItem("Save as Prefab")) {
                core::AssetManager::EnsureProjectRootWorkingDir();
                std::filesystem::path prefabPath = m_projectRoot / "Prefabs" / (tag + ".prefab");
                if (scene::Prefab::SavePrefab(entity, prefabPath)) {
                    RefreshProjectFiles();
                    PushLog("Saved prefab: " + prefabPath.generic_string(), 0);
                } else {
                    PushLog("Failed to save prefab: " + prefabPath.generic_string(), 2);
                }
            }
            ImGui::Separator();
            if (ImGui::MenuItem("Delete")) {
                PushUndoSnapshot(activeScene);
                activeScene.DestroyEntity(entity);
                m_selectedEntity = scene::Entity();
            }
            ImGui::EndPopup();
        }

        // Interactive Godot Eye (Visibility) & Lock Toggles
        ImDrawList* treeDl = ImGui::GetWindowDrawList();
        ImGui::SameLine(0.0f, 4.0f);
        ImVec2 eyePos = ImGui::GetCursorScreenPos();
        if (ImGui::InvisibleButton("##VisToggle", ImVec2(16.0f, 16.0f))) {
            if (isHidden) m_hiddenEntities.erase(entityUid);
            else m_hiddenEntities.insert(entityUid);
            isHidden = !isHidden;
        }
        ImU32 eyeCol = isHidden ? IM_COL32(105, 112, 125, 175)
                                : (ImGui::IsItemHovered() ? IM_COL32(130, 195, 245, 255) : IM_COL32(180, 192, 208, 225));
        DrawEyeIcon(treeDl, ImVec2(eyePos.x + 8.0f, eyePos.y + 8.0f), 6.0f, !isHidden, eyeCol);

        ImGui::SameLine(0.0f, 2.0f);
        ImVec2 lockPos = ImGui::GetCursorScreenPos();
        if (ImGui::InvisibleButton("##LockToggle", ImVec2(16.0f, 16.0f))) {
            if (isLocked) m_lockedEntities.erase(entityUid);
            else m_lockedEntities.insert(entityUid);
            isLocked = !isLocked;
        }
        ImU32 lockCol = isLocked ? IM_COL32(240, 175, 70, 255)
                                 : (ImGui::IsItemHovered() ? IM_COL32(130, 195, 245, 255) : IM_COL32(115, 124, 138, 165));
        DrawLockIcon(treeDl, ImVec2(lockPos.x + 8.0f, lockPos.y + 9.0f), 5.0f, isLocked, lockCol);

        ImGui::PopID();
        ImGui::PopID();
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

    // Entity Header Card with Godot Vector Icon and Bold Title
    NodeIconKind hdrKind = ClassifyEntityIcon(m_selectedEntity);
    ImVec2 hdrPos = ImGui::GetCursorScreenPos();
    DrawGodotNodeIcon(ImGui::GetWindowDrawList(), ImVec2(hdrPos.x, hdrPos.y + 1.0f), 17.0f, hdrKind, GetNodeIconColor(hdrKind));
    ImGui::Dummy(ImVec2(20.0f, 18.0f));
    ImGui::SameLine(0.0f, 5.0f);

    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.55f, 0.78f, 0.96f, 1.0f));
    if (m_fontBold) ImGui::PushFont(m_fontBold);
    ImGui::TextUnformatted(m_selectedEntity.GetTag().c_str());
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
    if (ImGui::IsItemActivated()) PushUndoSnapshot(activeScene);
    ImGui::Columns(1);
    ImGui::Spacing();

    // Filter bar
    ImGui::SetNextItemWidth(-1);
    ImGui::InputTextWithHint("##FilterProps", "Filter properties...", m_inspectorFilter, sizeof(m_inspectorFilter));
    ImGui::Spacing();

    std::string propFilter = m_inspectorFilter;
    std::transform(propFilter.begin(), propFilter.end(), propFilter.begin(), ::tolower);
    auto matchesFilter = [&](std::string_view sectionKeywords) {
        if (propFilter.empty()) return true;
        return sectionKeywords.find(propFilter) != std::string_view::npos;
    };

    if (ImGui::BeginTabBar("InspectorTabBar")) {
        if (ImGui::BeginTabItem("Inspector")) {
            auto beginCard = [](const char* title, ImVec4 headerCol, ImU32 accentCol) -> bool {
                ImGui::PushStyleColor(ImGuiCol_Header, headerCol);
                ImGui::PushStyleColor(ImGuiCol_HeaderHovered, ImVec4(headerCol.x + 0.06f, headerCol.y + 0.06f, headerCol.z + 0.06f, 0.90f));
                bool open = ImGui::CollapsingHeader(title, ImGuiTreeNodeFlags_DefaultOpen);
                ImVec2 hMin = ImGui::GetItemRectMin();
                ImVec2 hMax = ImGui::GetItemRectMax();
                ImGui::GetWindowDrawList()->AddRectFilled(
                    ImVec2(hMin.x, hMin.y + 1.0f),
                    ImVec2(hMin.x + 3.0f, hMax.y - 1.0f),
                    accentCol, 1.5f);
                ImGui::PopStyleColor(2);
                return open;
            };

            ImGui::BeginChild("##InspectorScroll", ImVec2(0, -64.0f), false);

            // ── 1. Transform Component Card ──
            if (m_selectedEntity.HasComponent<scene::TransformComponent>() &&
                matchesFilter("transform position rotation scale")) {
                if (beginCard("  Transform", ImVec4(0.15f, 0.25f, 0.39f, 0.85f), IM_COL32(76, 176, 245, 255))) {
                    auto& tc = m_selectedEntity.GetComponent<scene::TransformComponent>();

                    bool posAct = false;
                    DrawVec2Control("Position", tc.position, 0.0f, 1.0f, &posAct);
                    if (posAct) PushUndoSnapshot(activeScene);

                    ImGui::Columns(2, nullptr, false);
                    ImGui::SetColumnWidth(0, 75.0f);
                    ImGui::Text("Rotation");
                    ImGui::NextColumn();
                    ImGui::SetNextItemWidth(-1);
                    ImGui::DragFloat("##Rot", &tc.rotation, 1.0f, -360.0f, 360.0f, "%.1f deg");
                    if (ImGui::IsItemActivated()) PushUndoSnapshot(activeScene);
                    ImGui::Columns(1);

                    bool scaleAct = false;
                    DrawVec2Control("Scale", tc.scale, 1.0f, 1.0f, &scaleAct);
                    if (scaleAct) PushUndoSnapshot(activeScene);
                    ImGui::Spacing();
                }
            }

            // ── 2. Sprite2D Component Card ──
            if (m_selectedEntity.HasComponent<scene::SpriteRendererComponent>() &&
                matchesFilter("sprite2d color layer texture")) {
                if (beginCard("  Sprite2D", ImVec4(0.32f, 0.23f, 0.14f, 0.85f), IM_COL32(235, 165, 80, 255))) {
                    auto& sc = m_selectedEntity.GetComponent<scene::SpriteRendererComponent>();

                    ImGui::Columns(2, nullptr, false);
                    ImGui::SetColumnWidth(0, 75.0f);
                    ImGui::Text("Color");
                    ImGui::NextColumn();
                    ImGui::SetNextItemWidth(-1);
                    ImGui::ColorEdit4("##Color", &sc.color.r, ImGuiColorEditFlags_AlphaBar | ImGuiColorEditFlags_NoInputs);
                    if (ImGui::IsItemActivated()) PushUndoSnapshot(activeScene);
                    ImGui::Columns(1);

                    ImGui::Columns(2, nullptr, false);
                    ImGui::SetColumnWidth(0, 75.0f);
                    ImGui::Text("Layer");
                    ImGui::NextColumn();
                    ImGui::SetNextItemWidth(-1);
                    ImGui::InputInt("##Layer", &sc.sortingLayer);
                    if (ImGui::IsItemActivated()) PushUndoSnapshot(activeScene);
                    ImGui::Columns(1);

                    char texBuf[256]{};
                    strncpy_s(texBuf, sc.textureAssetId.c_str(), sizeof(texBuf) - 1);
                    ImGui::Columns(2, nullptr, false);
                    ImGui::SetColumnWidth(0, 75.0f);
                    ImGui::Text("Texture");
                    ImGui::NextColumn();
                    ImGui::SetNextItemWidth(-1);
                    if (ImGui::InputTextWithHint("##TexAsset", "Assets/custom_sprite.bmp", texBuf, sizeof(texBuf))) {
                        sc.textureAssetId = texBuf;
                    }
                    if (ImGui::IsItemActivated()) PushUndoSnapshot(activeScene);
                    ImGui::Columns(1);

                    // Live OpenGL Texture / Color Swatch Preview Row
                    const rhi::Texture2D* previewTex = ResolveTextureAsset(sc.textureAssetId);
                    ImGui::Columns(2, nullptr, false);
                    ImGui::SetColumnWidth(0, 75.0f);
                    ImGui::Text("Preview");
                    ImGui::NextColumn();
                    if (previewTex && previewTex->IsValid()) {
                        ImGui::Image(static_cast<ImTextureID>(previewTex->GetRendererID()),
                                     ImVec2(28.0f, 28.0f), ImVec2(0.0f, 1.0f), ImVec2(1.0f, 0.0f));
                        ImGui::SameLine();
                        ImGui::TextDisabled("%ux%u BMP", previewTex->GetWidth(), previewTex->GetHeight());
                    } else {
                        ImGui::ColorButton("##TexTintPrev",
                                           ImVec4(sc.color.r, sc.color.g, sc.color.b, sc.color.a),
                                           ImGuiColorEditFlags_NoTooltip, ImVec2(28.0f, 28.0f));
                        ImGui::SameLine();
                        ImGui::TextDisabled(sc.textureAssetId.empty() ? "Solid Tint" : "Procedural");
                    }
                    ImGui::Columns(1);
                    ImGui::Spacing();
                }
            }

            // ── 3. CharacterBody2D / Rigidbody2D Component Card ──
            if (m_selectedEntity.HasComponent<scene::Rigidbody2DComponent>() &&
                matchesFilter("characterbody2d rigidbody type mass gravity fixed rotation velocity")) {
                if (beginCard("  CharacterBody2D", ImVec4(0.14f, 0.33f, 0.22f, 0.85f), IM_COL32(95, 215, 145, 255))) {
                    auto& rb = m_selectedEntity.GetComponent<scene::Rigidbody2DComponent>();
                    const char* types[] = {"Static", "Kinematic", "Dynamic"};
                    int curType = static_cast<int>(rb.type);

                    ImGui::Columns(2, nullptr, false);
                    ImGui::SetColumnWidth(0, 75.0f);
                    ImGui::Text("Type");
                    ImGui::NextColumn();
                    ImGui::SetNextItemWidth(-1);
                    if (ImGui::Combo("##RbType", &curType, types, 3)) {
                        PushUndoSnapshot(activeScene);
                        rb.type = static_cast<scene::RigidbodyType>(curType);
                    }
                    ImGui::Columns(1);

                    ImGui::Columns(2, nullptr, false);
                    ImGui::SetColumnWidth(0, 75.0f);
                    ImGui::Text("Mass");
                    ImGui::NextColumn();
                    ImGui::SetNextItemWidth(-1);
                    ImGui::DragFloat("##Mass", &rb.mass, 0.1f, 0.1f, 100.0f, "%.1f kg");
                    if (ImGui::IsItemActivated()) PushUndoSnapshot(activeScene);
                    ImGui::Columns(1);

                    ImGui::Columns(2, nullptr, false);
                    ImGui::SetColumnWidth(0, 75.0f);
                    ImGui::Text("Gravity");
                    ImGui::NextColumn();
                    ImGui::SetNextItemWidth(-1);
                    ImGui::DragFloat("##Grav", &rb.gravityScale, 0.1f, -5.0f, 5.0f, "%.1fx");
                    if (ImGui::IsItemActivated()) PushUndoSnapshot(activeScene);
                    ImGui::Columns(1);

                    ImGui::Columns(2, nullptr, false);
                    ImGui::SetColumnWidth(0, 75.0f);
                    ImGui::Text("Fixed Rot");
                    ImGui::NextColumn();
                    if (ImGui::Checkbox("##FixRot", &rb.fixedRotation)) {
                        PushUndoSnapshot(activeScene);
                    }
                    ImGui::Columns(1);

                    // Readout of live linear velocity
                    DrawVec2Control("Velocity", rb.linearVelocity, 0.0f, 0.0f);
                    ImGui::Spacing();
                }
            }

            // ── 4. BoxCollider2D Component Card ──
            if (m_selectedEntity.HasComponent<scene::BoxCollider2DComponent>() &&
                matchesFilter("boxcollider2d size offset trigger sensor")) {
                if (beginCard("  BoxCollider2D", ImVec4(0.36f, 0.25f, 0.15f, 0.85f), IM_COL32(235, 145, 70, 255))) {
                    auto& bc = m_selectedEntity.GetComponent<scene::BoxCollider2DComponent>();
                    bool sizeAct = false;
                    DrawVec2Control("Size", bc.size, 16.0f, 1.0f, &sizeAct);
                    if (sizeAct) PushUndoSnapshot(activeScene);

                    bool offAct = false;
                    DrawVec2Control("Offset", bc.offset, 0.0f, 1.0f, &offAct);
                    if (offAct) PushUndoSnapshot(activeScene);

                    ImGui::Columns(2, nullptr, false);
                    ImGui::SetColumnWidth(0, 75.0f);
                    ImGui::Text("Trigger");
                    ImGui::NextColumn();
                    if (ImGui::Checkbox("Is Sensor", &bc.isTrigger)) {
                        PushUndoSnapshot(activeScene);
                    }
                    ImGui::Columns(1);
                    ImGui::Spacing();
                }
            }

            // ── 5. Camera2D Component Card ──
            if (m_selectedEntity.HasComponent<scene::Camera2DComponent>() &&
                matchesFilter("camera2d zoom primary clear")) {
                if (beginCard("  Camera2D", ImVec4(0.24f, 0.19f, 0.38f, 0.85f), IM_COL32(175, 130, 245, 255))) {
                    auto& cc = m_selectedEntity.GetComponent<scene::Camera2DComponent>();

                    ImGui::Columns(2, nullptr, false);
                    ImGui::SetColumnWidth(0, 75.0f);
                    ImGui::Text("Zoom");
                    ImGui::NextColumn();
                    ImGui::SetNextItemWidth(-1);
                    ImGui::DragFloat("##CamZoom", &cc.zoom, 0.05f, 0.1f, 8.0f, "%.2fx");
                    if (ImGui::IsItemActivated()) PushUndoSnapshot(activeScene);
                    ImGui::Columns(1);

                    ImGui::Columns(2, nullptr, false);
                    ImGui::SetColumnWidth(0, 75.0f);
                    ImGui::Text("Primary");
                    ImGui::NextColumn();
                    if (ImGui::Checkbox("##CamPrimary", &cc.isPrimary)) {
                        PushUndoSnapshot(activeScene);
                    }
                    ImGui::Columns(1);

                    ImGui::Columns(2, nullptr, false);
                    ImGui::SetColumnWidth(0, 75.0f);
                    ImGui::Text("Clear");
                    ImGui::NextColumn();
                    ImGui::ColorEdit4("##CamClear", &cc.clearColor.r, ImGuiColorEditFlags_NoInputs);
                    if (ImGui::IsItemActivated()) PushUndoSnapshot(activeScene);
                    ImGui::Columns(1);

                    if (ImGui::SmallButton("Remove Camera2D")) {
                        PushUndoSnapshot(activeScene);
                        m_selectedEntity.RemoveComponent<scene::Camera2DComponent>();
                    }
                    ImGui::Spacing();
                }
            }

            // ── 6. Script Component Card ──
            if (m_selectedEntity.HasComponent<scene::ScriptComponent>() &&
                matchesFilter("script class enabled")) {
                if (beginCard("  Script Component", ImVec4(0.24f, 0.18f, 0.36f, 0.85f), IM_COL32(150, 135, 245, 255))) {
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
                    if (ImGui::IsItemActivated()) PushUndoSnapshot(activeScene);
                    ImGui::Columns(1);

                    ImGui::Columns(2, nullptr, false);
                    ImGui::SetColumnWidth(0, 75.0f);
                    ImGui::Text("Enabled");
                    ImGui::NextColumn();
                    if (ImGui::Checkbox("##ScriptEnabled", &sc.enabled)) {
                        PushUndoSnapshot(activeScene);
                    }
                    ImGui::Columns(1);

                    if (ImGui::Button("Open in Script Editor", ImVec2(-1, 24))) {
                        std::filesystem::path hppPath = m_projectRoot / "Scripts" / (sc.className + ".hpp");
                        std::filesystem::path csPath = m_projectRoot / "Scripts" / (sc.className + ".cs");
                        if (std::filesystem::exists(hppPath)) {
                            OpenFileInScriptWorkspace(hppPath);
                        } else if (std::filesystem::exists(csPath)) {
                            OpenFileInScriptWorkspace(csPath);
                        }
                        m_currentWorkspace = WorkspaceMode::Script;
                    }
                    if (ImGui::SmallButton("Remove Script")) {
                        PushUndoSnapshot(activeScene);
                        m_selectedEntity.RemoveComponent<scene::ScriptComponent>();
                    }
                    ImGui::Spacing();
                }
            } else if (m_selectedEntity.GetTag() == "Player") {
                if (beginCard("  Native Script: PlayerController", ImVec4(0.24f, 0.18f, 0.36f, 0.85f), IM_COL32(150, 135, 245, 255))) {
                    ImGui::TextDisabled("File: PlayerController.hpp");
                    if (ImGui::Button("Open in Script Editor", ImVec2(-1, 24))) {
                        std::filesystem::path hppPath = m_projectRoot / "Scripts" / "PlayerController.hpp";
                        if (std::filesystem::exists(hppPath)) {
                            OpenFileInScriptWorkspace(hppPath);
                        }
                        m_currentWorkspace = WorkspaceMode::Script;
                    }
                    ImGui::Spacing();
                }
            }

            // ── 7. AudioSource Component Card ──
            if (m_selectedEntity.HasComponent<scene::AudioSourceComponent>() &&
                matchesFilter("audiosource sound effect volume play loop")) {
                if (beginCard("  AudioSource", ImVec4(0.36f, 0.18f, 0.30f, 0.85f), IM_COL32(235, 115, 195, 255))) {
                    auto& ac = m_selectedEntity.GetComponent<scene::AudioSourceComponent>();
                    const char* effects[] = {"Jump", "Collect", "HazardHit", "LevelWin"};
                    ImGui::Columns(2, nullptr, false);
                    ImGui::SetColumnWidth(0, 75.0f);
                    ImGui::Text("Effect");
                    ImGui::NextColumn();
                    ImGui::SetNextItemWidth(-1);
                    if (ImGui::Combo("##AudEff", &ac.soundEffect, effects, 4)) {
                        PushUndoSnapshot(activeScene);
                    }
                    ImGui::Columns(1);

                    ImGui::Columns(2, nullptr, false);
                    ImGui::SetColumnWidth(0, 75.0f);
                    ImGui::Text("Volume");
                    ImGui::NextColumn();
                    ImGui::SetNextItemWidth(-1);
                    ImGui::SliderFloat("##AudVol", &ac.volume, 0.0f, 1.0f, "%.2f");
                    if (ImGui::IsItemActivated()) PushUndoSnapshot(activeScene);
                    ImGui::Columns(1);

                    ImGui::Columns(2, nullptr, false);
                    ImGui::SetColumnWidth(0, 75.0f);
                    ImGui::Text("On Start");
                    ImGui::NextColumn();
                    if (ImGui::Checkbox("##AudStart", &ac.playOnStart)) PushUndoSnapshot(activeScene);
                    ImGui::Columns(1);

                    if (ImGui::SmallButton("Test Sound")) {
                        int idx = std::clamp(ac.soundEffect, 0, 3);
                        audio::AudioEngine::PlayEffect(static_cast<audio::SoundEffect>(idx));
                    }
                    ImGui::SameLine();
                    if (ImGui::SmallButton("Remove AudioSource")) {
                        PushUndoSnapshot(activeScene);
                        m_selectedEntity.RemoveComponent<scene::AudioSourceComponent>();
                    }
                    ImGui::Spacing();
                }
            }

            // ── 8. AnimationPlayer Component Card ──
            if (m_selectedEntity.HasComponent<scene::AnimationPlayerComponent>() &&
                matchesFilter("animationplayer clip frame duration playing loop")) {
                if (beginCard("  AnimationPlayer", ImVec4(0.18f, 0.31f, 0.37f, 0.85f), IM_COL32(95, 215, 235, 255))) {
                    auto& ap = m_selectedEntity.GetComponent<scene::AnimationPlayerComponent>();
                    char clipBuf[64]{};
                    strncpy_s(clipBuf, ap.defaultClip.c_str(), sizeof(clipBuf) - 1);

                    ImGui::Columns(2, nullptr, false);
                    ImGui::SetColumnWidth(0, 75.0f);
                    ImGui::Text("Clip");
                    ImGui::NextColumn();
                    ImGui::SetNextItemWidth(-1);
                    if (ImGui::InputText("##AnimClip", clipBuf, sizeof(clipBuf))) {
                        ap.defaultClip = clipBuf;
                    }
                    if (ImGui::IsItemActivated()) PushUndoSnapshot(activeScene);
                    ImGui::Columns(1);

                    ImGui::Columns(2, nullptr, false);
                    ImGui::SetColumnWidth(0, 75.0f);
                    ImGui::Text("Frame Dur");
                    ImGui::NextColumn();
                    ImGui::SetNextItemWidth(-1);
                    ImGui::DragFloat("##AnimDur", &ap.frameDuration, 0.01f, 0.02f, 2.0f, "%.2f s");
                    if (ImGui::IsItemActivated()) PushUndoSnapshot(activeScene);
                    ImGui::Columns(1);

                    ImGui::Columns(2, nullptr, false);
                    ImGui::SetColumnWidth(0, 75.0f);
                    ImGui::Text("Playing");
                    ImGui::NextColumn();
                    if (ImGui::Checkbox("##AnimPlay", &ap.playing)) PushUndoSnapshot(activeScene);
                    ImGui::SameLine();
                    if (ImGui::Checkbox("Loop##AnimLoop", &ap.loop)) PushUndoSnapshot(activeScene);
                    ImGui::Columns(1);

                    if (ImGui::SmallButton("Remove AnimationPlayer")) {
                        PushUndoSnapshot(activeScene);
                        m_selectedEntity.RemoveComponent<scene::AnimationPlayerComponent>();
                    }
                    ImGui::Spacing();
                }
            }

            ImGui::EndChild();

            // ── Fixed Action Buttons Footer ──
            ImGui::Separator();

            float availW = ImGui::GetContentRegionAvail().x;
            if (ImGui::Button("+ Add Component", ImVec2(availW, 24))) {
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
                if (!m_selectedEntity.HasComponent<scene::AudioSourceComponent>() && ImGui::MenuItem("AudioSource")) {
                    PushUndoSnapshot(activeScene);
                    m_selectedEntity.AddComponent<scene::AudioSourceComponent>(0, false);
                }
                if (!m_selectedEntity.HasComponent<scene::AnimationPlayerComponent>() && ImGui::MenuItem("AnimationPlayer")) {
                    PushUndoSnapshot(activeScene);
                    m_selectedEntity.AddComponent<scene::AnimationPlayerComponent>("Idle", 0.25f, true);
                }
                ImGui::EndPopup();
            }

            float halfBtnW = (availW - ImGui::GetStyle().ItemSpacing.x) * 0.5f;
            if (ImGui::Button("Focus (F)", ImVec2(halfBtnW, 24))) {
                if (m_selectedEntity.HasComponent<scene::TransformComponent>())
                    m_cameraPosition = m_selectedEntity.GetComponent<scene::TransformComponent>().position;
            }
            ImGui::SameLine();
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.65f, 0.20f, 0.20f, 1.0f));
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.80f, 0.26f, 0.26f, 1.0f));
            if (ImGui::Button("Delete Entity", ImVec2(halfBtnW, 24)) && !IsPlayMode()) {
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

void EditorLayer::RenderBottomPanel(scene::Scene& activeScene) {
    ImGuiWindowFlags flags = ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize |
                             ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings |
                             ImGuiWindowFlags_NoTitleBar;
    if (m_bottomCollapsed) flags |= ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse;

    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.098f, 0.114f, 0.145f, 1.00f));
    if (ImGui::Begin("##BottomPanel", nullptr, flags)) {
        float panelW = ImGui::GetWindowWidth();
        if (ImGui::BeginTabBar("BottomTabs")) {
            if (ImGui::BeginTabItem("Output")) {
                m_bottomTab = 0;
                if (!m_bottomCollapsed) RenderConsolePanel();
                ImGui::EndTabItem();
            }
            if (ImGui::BeginTabItem("Sprite Studio")) {
                m_bottomTab = 1;
                if (!m_bottomCollapsed) RenderSpriteStudioPanel();
                ImGui::EndTabItem();
            }
            if (ImGui::BeginTabItem("Tile Studio")) {
                m_bottomTab = 2;
                if (!m_bottomCollapsed) RenderTileStudioPanel(activeScene);
                ImGui::EndTabItem();
            }
            if (ImGui::BeginTabItem("Academy")) {
                m_bottomTab = 3;
                if (!m_bottomCollapsed) RenderAcademyPanel();
                ImGui::EndTabItem();
            }
            ImGui::EndTabBar();
        }

        // Pin Collapse toggle strictly to the top-right corner of the drawer
        ImGui::SetCursorPos(ImVec2(panelW - 76.0f, 6.0f));
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.157f, 0.184f, 0.231f, 1.0f));
        if (ImGui::Button(m_bottomCollapsed ? "Expand" : "Minimize", ImVec2(66.0f, 20.0f))) {
            m_bottomCollapsed = !m_bottomCollapsed;
        }
        ImGui::PopStyleColor();

        ImGui::End();
    }
    ImGui::PopStyleColor();
}

void EditorLayer::RenderConsolePanel() {
    int warnCount = 0;
    int errCount = 0;
    for (const auto& entry : s_logBuffer) {
        if (entry.level == 1) ++warnCount;
        else if (entry.level == 2) ++errCount;
    }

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

    char warnLabel[32]{};
    std::snprintf(warnLabel, sizeof(warnLabel), "Warn (%d)##WarnBtn", warnCount);
    ImGui::SameLine();
    ImGui::PushStyleColor(ImGuiCol_Button, m_consoleLevelFilter == 2 ? ImVec4(0.70f, 0.55f, 0.15f, 1.0f) : ImVec4(0.16f, 0.18f, 0.22f, 1.0f));
    if (ImGui::SmallButton(warnLabel)) m_consoleLevelFilter = 2;
    ImGui::PopStyleColor();

    char errLabel[32]{};
    std::snprintf(errLabel, sizeof(errLabel), "Errors (%d)##ErrBtn", errCount);
    ImGui::SameLine();
    ImGui::PushStyleColor(ImGuiCol_Button, m_consoleLevelFilter == 3 ? ImVec4(0.75f, 0.22f, 0.22f, 1.0f) : ImVec4(0.16f, 0.18f, 0.22f, 1.0f));
    if (ImGui::SmallButton(errLabel)) m_consoleLevelFilter = 3;
    ImGui::PopStyleColor();

    ImGui::SameLine();
    ImGui::SetNextItemWidth(165.0f);
    ImGui::InputTextWithHint("##ConsoleFilter", "Filter output...", m_consoleFilter, sizeof(m_consoleFilter));

    std::string filterLower = m_consoleFilter;
    std::transform(filterLower.begin(), filterLower.end(), filterLower.begin(), ::tolower);

    ImGui::Separator();

    ImGui::BeginChild("ConsoleScroll", ImVec2(0, 0), false, ImGuiWindowFlags_HorizontalScrollbar);
    if (m_fontCode) ImGui::PushFont(m_fontCode);

    for (const auto& entry : s_logBuffer) {
        if (m_consoleLevelFilter == 1 && entry.level != 0) continue;
        if (m_consoleLevelFilter == 2 && entry.level != 1) continue;
        if (m_consoleLevelFilter == 3 && entry.level != 2) continue;
        if (!filterLower.empty()) {
            std::string msgLower = entry.message;
            std::transform(msgLower.begin(), msgLower.end(), msgLower.begin(), ::tolower);
            if (msgLower.find(filterLower) == std::string::npos) continue;
        }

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

        ImVec4 col = ImVec4(0.60f, 0.65f, 0.75f, 1.0f);
        if (entry.extension == ".scene") {
            col = ImVec4(0.40f, 0.85f, 0.50f, 1.0f);
        } else if (entry.extension == ".hpp" || entry.extension == ".cpp" || entry.extension == ".cs") {
            col = ImVec4(0.95f, 0.65f, 0.25f, 1.0f);
        } else if (entry.extension == ".png" || entry.extension == ".bmp" || entry.extension == ".ppm") {
            col = ImVec4(0.35f, 0.70f, 0.95f, 1.0f);
        } else if (entry.extension == ".wav" || entry.extension == ".ogg") {
            col = ImVec4(0.95f, 0.45f, 0.75f, 1.0f);
        } else if (entry.extension == ".prefab") {
            col = ImVec4(0.85f, 0.70f, 0.95f, 1.0f);
        }

        ImGui::PushID(entry.relativePath.c_str());
        ImDrawList* fsDl = ImGui::GetWindowDrawList();
        ImVec2 fiPos = ImGui::GetCursorScreenPos();
        ImU32 fiCol = ImGui::ColorConvertFloat4ToU32(col);
        fsDl->AddRect(ImVec2(fiPos.x + 2.0f, fiPos.y + 2.0f),
                      ImVec2(fiPos.x + 12.0f, fiPos.y + 14.0f), fiCol, 1.5f, 0, 1.4f);
        fsDl->AddLine(ImVec2(fiPos.x + 4.0f, fiPos.y + 6.0f),
                      ImVec2(fiPos.x + 10.0f, fiPos.y + 6.0f), fiCol, 1.2f);
        fsDl->AddLine(ImVec2(fiPos.x + 4.0f, fiPos.y + 9.0f),
                      ImVec2(fiPos.x + 10.0f, fiPos.y + 9.0f), fiCol, 1.2f);
        ImGui::Dummy(ImVec2(14.0f, 15.0f));
        ImGui::SameLine(0.0f, 4.0f);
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
        } else if (entry.extension == ".prefab" && !IsPlayMode()) {
            ImGui::SameLine();
            if (ImGui::SmallButton("Spawn")) {
                PushUndoSnapshot(activeScene);
                scene::Entity spawned = scene::Prefab::Instantiate(activeScene, entry.fullPath);
                if (spawned.IsValid()) {
                    m_selectedEntity = spawned;
                    PushLog("Spawned prefab: " + entry.relativePath, 0);
                } else {
                    PushLog("Failed to spawn prefab: " + entry.relativePath, 2);
                }
            }
        } else if (entry.extension == ".bmp") {
            ImGui::SameLine();
            if (ImGui::SmallButton("Studio")) {
                uint32_t bw = 0, bh = 0;
                std::vector<uint8_t> rgba;
                if (rhi::Texture2D::DecodeBmpFile(entry.fullPath, bw, bh, rgba) && bw <= 64 && bh <= 64) {
                    m_spriteStudio.Resize(bw, bh);
                    bool prevSym = m_spriteStudio.IsSymmetryHorizontal();
                    m_spriteStudio.SetSymmetryHorizontal(false);
                    for (uint32_t y = 0; y < bh; ++y) {
                        uint32_t srcRow = bh - 1 - y;
                        for (uint32_t x = 0; x < bw; ++x) {
                            size_t idx = (static_cast<size_t>(srcRow) * bw + x) * 4;
                            m_spriteStudio.SetPixel(x, y, {
                                rgba[idx + 0] / 255.0f,
                                rgba[idx + 1] / 255.0f,
                                rgba[idx + 2] / 255.0f,
                                rgba[idx + 3] / 255.0f
                            });
                        }
                    }
                    m_spriteStudio.SetSymmetryHorizontal(prevSym);
                    strncpy_s(m_studioExportName, entry.filename.c_str(), sizeof(m_studioExportName) - 1);
                    m_bottomCollapsed = false;
                    m_bottomTab = 1;
                    PushLog("Loaded sprite into Studio: " + entry.relativePath, 0);
                } else {
                    PushLog("Failed to load BMP (max 64x64): " + entry.relativePath, 1);
                }
            }
            if (m_selectedEntity.IsValid() &&
                m_selectedEntity.HasComponent<scene::SpriteRendererComponent>()) {
                ImGui::SameLine();
                if (ImGui::SmallButton("Assign")) {
                    PushUndoSnapshot(activeScene);
                    m_selectedEntity.GetComponent<scene::SpriteRendererComponent>().textureAssetId = entry.relativePath;
                    m_textureCache.erase(entry.relativePath);
                    PushLog("Assigned texture " + entry.relativePath + " to " + m_selectedEntity.GetTag(), 0);
                }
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
            m_textureCache.clear();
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

    ImGui::SameLine(0.0f, 12.0f);
    ImGui::TextDisabled("| Size:");
    ImGui::SameLine(0.0f, 4.0f);
    if (ImGui::SmallButton("8x8")) m_spriteStudio.Resize(8, 8);
    ImGui::SameLine(0.0f, 3.0f);
    if (ImGui::SmallButton("16x16")) m_spriteStudio.Resize(16, 16);
    ImGui::SameLine(0.0f, 3.0f);
    if (ImGui::SmallButton("32x32")) m_spriteStudio.Resize(32, 32);

    ImGui::SameLine(0.0f, 10.0f);
    ImGui::TextDisabled("| Proc:");
    ImGui::SameLine(0.0f, 4.0f);
    if (ImGui::SmallButton("Circle")) m_spriteStudio.GeneratePreset(renderer::StudioPreset::Circle, m_studioDrawColor);
    ImGui::SameLine(0.0f, 3.0f);
    if (ImGui::SmallButton("Gem")) m_spriteStudio.GeneratePreset(renderer::StudioPreset::Gem, m_studioDrawColor);
    ImGui::SameLine(0.0f, 3.0f);
    if (ImGui::SmallButton("Crate")) m_spriteStudio.GeneratePreset(renderer::StudioPreset::Crate, m_studioDrawColor);
    ImGui::SameLine(0.0f, 3.0f);
    if (ImGui::SmallButton("Tree")) m_spriteStudio.GeneratePreset(renderer::StudioPreset::Tree, m_studioDrawColor);
    ImGui::SameLine(0.0f, 3.0f);
    if (ImGui::SmallButton("Rock")) m_spriteStudio.GeneratePreset(renderer::StudioPreset::Rock, m_studioDrawColor);
    ImGui::SameLine(0.0f, 3.0f);
    if (ImGui::SmallButton("Cloud")) m_spriteStudio.GeneratePreset(renderer::StudioPreset::Cloud, m_studioDrawColor);

    const uint32_t sw = m_spriteStudio.GetWidth();
    const uint32_t sh = m_spriteStudio.GetHeight();
    const float canvasSpan = std::clamp(ImGui::GetContentRegionAvail().y - 4.0f, 64.0f, 160.0f);
    const float cellSz = std::max(2.0f, canvasSpan / static_cast<float>(std::max(sw, sh)));

    ImVec2 canvasStart = ImGui::GetCursorScreenPos();
    ImDrawList* dl = ImGui::GetWindowDrawList();

    for (uint32_t y = 0; y < sh; ++y) {
        for (uint32_t x = 0; x < sw; ++x) {
            ImVec2 pMin(canvasStart.x + x * cellSz, canvasStart.y + y * cellSz);
            ImVec2 pMax(pMin.x + cellSz, pMin.y + cellSz);
            bool checker = ((x + y) & 1u) == 0;
            dl->AddRectFilled(pMin, pMax, checker ? IM_COL32(34, 38, 46, 255) : IM_COL32(26, 29, 36, 255));
            core::Color4 pix = m_spriteStudio.GetPixel(x, y);
            if (pix.a > 0.01f) {
                dl->AddRectFilled(pMin, pMax, ImGui::ColorConvertFloat4ToU32(ImVec4(pix.r, pix.g, pix.b, pix.a)));
            }
            if (cellSz >= 4.0f) {
                dl->AddRect(pMin, pMax, IM_COL32(42, 46, 54, 180));
            }
        }
    }

    ImGui::InvisibleButton("##SSCanvas", ImVec2(sw * cellSz, sh * cellSz),
                           ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight);
    bool leftClick = ImGui::IsItemClicked(ImGuiMouseButton_Left);
    bool leftActive = ImGui::IsItemActive() && ImGui::IsMouseDown(ImGuiMouseButton_Left);
    bool rightDown = ImGui::IsItemHovered() && ImGui::IsMouseDown(ImGuiMouseButton_Right);
    if (leftClick || (leftActive && m_studioTool != renderer::DrawTool::Fill) || rightDown) {
        ImVec2 mp = ImGui::GetMousePos();
        int cx = static_cast<int>((mp.x - canvasStart.x) / cellSz);
        int cy = static_cast<int>((mp.y - canvasStart.y) / cellSz);
        if (cx >= 0 && cx < static_cast<int>(sw) && cy >= 0 && cy < static_cast<int>(sh)) {
            if (rightDown) {
                m_spriteStudio.UseTool(renderer::DrawTool::Eraser, static_cast<uint32_t>(cx), static_cast<uint32_t>(cy), m_studioDrawColor);
            } else if (m_studioTool == renderer::DrawTool::EyeDropper) {
                m_studioDrawColor = m_spriteStudio.GetPixel(static_cast<uint32_t>(cx), static_cast<uint32_t>(cy));
            } else {
                m_spriteStudio.UseTool(m_studioTool, static_cast<uint32_t>(cx), static_cast<uint32_t>(cy), m_studioDrawColor);
            }
        }
    }

    // Live 1:1 / Scaled Sprite Preview beside canvas
    ImGui::SameLine(0.0f, 16.0f);
    ImGui::BeginGroup();
    ImGui::TextDisabled("Preview (%ux%u)", sw, sh);
    ImVec2 prevPos = ImGui::GetCursorScreenPos();
    float prevSz = 64.0f;
    float prevCell = prevSz / static_cast<float>(std::max(sw, sh));
    dl->AddRectFilled(prevPos, ImVec2(prevPos.x + prevSz, prevPos.y + prevSz), IM_COL32(20, 23, 28, 255));
    for (uint32_t y = 0; y < sh; ++y) {
        for (uint32_t x = 0; x < sw; ++x) {
            core::Color4 pix = m_spriteStudio.GetPixel(x, y);
            if (pix.a > 0.01f) {
                ImVec2 a(prevPos.x + x * prevCell, prevPos.y + y * prevCell);
                ImVec2 b(a.x + prevCell, a.y + prevCell);
                dl->AddRectFilled(a, b, ImGui::ColorConvertFloat4ToU32(ImVec4(pix.r, pix.g, pix.b, pix.a)));
            }
        }
    }
    dl->AddRect(prevPos, ImVec2(prevPos.x + prevSz, prevPos.y + prevSz), IM_COL32(71, 140, 191, 180));
    ImGui::Dummy(ImVec2(prevSz, prevSz));
    ImGui::TextDisabled("Right-click: Erase");
    ImGui::EndGroup();
}

void EditorLayer::RenderTileStudioPanel(scene::Scene& activeScene) {
    ImVec4 activeCol = ImVec4(0.278f, 0.549f, 0.749f, 0.85f);
    ImVec4 idleCol = ImVec4(0.165f, 0.188f, 0.227f, 1.0f);

    auto brushBtn = [&](const char* label, int brushId) {
        ImGui::PushStyleColor(ImGuiCol_Button, m_tileBrush == brushId ? activeCol : idleCol);
        if (ImGui::SmallButton(label)) m_tileBrush = brushId;
        ImGui::PopStyleColor();
    };

    brushBtn("Ground", 1);
    ImGui::SameLine();
    brushBtn("Hazard", 2);
    ImGui::SameLine();
    brushBtn("Gem", 3);
    ImGui::SameLine();
    brushBtn("Erase", 0);
    ImGui::SameLine();
    ImGui::TextDisabled("| Origin:");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(130.0f);
    ImGui::DragFloat2("##TileOrigin", &m_tilemapOrigin.x, 4.0f, -2000.0f, 2000.0f, "%.0f");
    ImGui::SameLine();
    if (ImGui::SmallButton("Clear")) m_tilemap.Clear();
    ImGui::SameLine();
    ImGui::BeginDisabled(IsPlayMode());
    if (ImGui::SmallButton("Bake to Scene")) {
        auto defs = m_tilemap.GetColliderDefs(m_tilemapOrigin);
        if (!defs.empty()) {
            PushUndoSnapshot(activeScene);
            for (const auto& def : defs) {
                std::string entTag = "Platform_Tile";
                core::Color4 col{0.25f, 0.55f, 0.35f, 1.0f};
                if (def.tag == "Hazard") {
                    entTag = "Spikes";
                    col = {0.9f, 0.2f, 0.2f, 1.0f};
                } else if (def.tag == "Collectible") {
                    entTag = "Gem";
                    col = {1.0f, 0.85f, 0.1f, 1.0f};
                }
                scene::Entity tileEnt = activeScene.CreateEntity(entTag);
                auto& tc = tileEnt.GetComponent<scene::TransformComponent>();
                tc.position = def.position;
                tc.scale = def.size;
                tileEnt.AddComponent<scene::SpriteRendererComponent>(col);
                if (!def.isTrigger) {
                    tileEnt.AddComponent<scene::Rigidbody2DComponent>(scene::RigidbodyType::Static);
                }
                tileEnt.AddComponent<scene::BoxCollider2DComponent>(def.size, def.isTrigger);
            }
            PushLog("Baked " + std::to_string(defs.size()) + " tiles into active scene", 0);
        } else {
            PushLog("Tilemap is empty; paint tiles before baking", 1);
        }
    }
    ImGui::EndDisabled();

    ImGui::BeginChild("##TileGridScroll", ImVec2(0, 0), false, ImGuiWindowFlags_HorizontalScrollbar);
    const uint32_t mw = m_tilemap.GetWidth();
    const uint32_t mh = m_tilemap.GetHeight();
    constexpr float cell = 18.0f;
    ImVec2 start = ImGui::GetCursorScreenPos();
    ImDrawList* dl = ImGui::GetWindowDrawList();

    for (uint32_t row = 0; row < mh; ++row) {
        uint32_t tileY = mh - 1 - row;
        for (uint32_t x = 0; x < mw; ++x) {
            ImVec2 pMin(start.x + x * cell, start.y + row * cell);
            ImVec2 pMax(pMin.x + cell, pMin.y + cell);
            const auto* t = m_tilemap.GetTile(x, tileY);
            ImU32 fill = IM_COL32(28, 32, 39, 255);
            if (t && t->id >= 0) {
                if (t->isHazard) fill = IM_COL32(220, 60, 60, 235);
                else if (t->isCollectible) fill = IM_COL32(245, 208, 45, 235);
                else if (t->isSolid) fill = IM_COL32(65, 145, 92, 235);
            }
            dl->AddRectFilled(pMin, pMax, fill);
            dl->AddRect(pMin, pMax, IM_COL32(52, 58, 68, 255));
        }
    }

    ImGui::InvisibleButton("##TileGrid", ImVec2(mw * cell, mh * cell),
                           ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight);
    bool paintLeft = (ImGui::IsItemClicked(ImGuiMouseButton_Left) ||
                      (ImGui::IsItemActive() && ImGui::IsMouseDown(ImGuiMouseButton_Left)));
    bool eraseRight = ImGui::IsItemHovered() && ImGui::IsMouseDown(ImGuiMouseButton_Right);
    if (paintLeft || eraseRight) {
        ImVec2 mp = ImGui::GetMousePos();
        int gx = static_cast<int>((mp.x - start.x) / cell);
        int grow = static_cast<int>((mp.y - start.y) / cell);
        if (gx >= 0 && gx < static_cast<int>(mw) && grow >= 0 && grow < static_cast<int>(mh)) {
            uint32_t tileY = mh - 1 - static_cast<uint32_t>(grow);
            int brush = eraseRight ? 0 : m_tileBrush;
            renderer::Tile tile{};
            if (brush == 1) tile = {1, true, false, false};
            else if (brush == 2) tile = {2, false, true, false};
            else if (brush == 3) tile = {3, false, false, true};
            m_tilemap.SetTile(static_cast<uint32_t>(gx), tileY, tile);
        }
    }
    ImGui::EndChild();
}

void EditorLayer::RenderAcademyPanel() {
    const auto& lessons = m_academy.GetLessons();
    size_t completedCount = m_academy.GetCompletedLessonCount();

    ImGui::Text("AKIRA Academy — Offline Learning Workspace");
    ImGui::SameLine();
    if (ImGui::SmallButton("Regenerate Capstone")) {
        core::AssetManager::EnsureProjectRootWorkingDir();
        m_academy.GenerateFirstStepsCapstone(m_projectRoot);
        RefreshProjectFiles();
        PushLog("Generated First Steps capstone project", 0);
    }
    ImGui::SameLine();
    if (ImGui::SmallButton("Reset Progress")) {
        m_academy.ResetLearningProgress();
        completedCount = m_academy.GetCompletedLessonCount();
        PushLog("Reset AKIRA Academy learning progress", 0);
    }
    ImGui::SameLine();
    ImGui::SetNextItemWidth(180.0f);
    ImGui::InputTextWithHint("##AcademySearch", "Search concepts/notes...", m_academySearch, sizeof(m_academySearch));
    ImGui::SameLine();
    ImGui::Checkbox("Bookmarks Only", &m_academyBookmarksOnly);

    float progress = lessons.empty() ? 0.0f : static_cast<float>(completedCount) / static_cast<float>(lessons.size());
    char progOverlay[48]{};
    std::snprintf(progOverlay, sizeof(progOverlay), "%zu / %zu Lessons Completed", completedCount, lessons.size());
    ImGui::PushStyleColor(ImGuiCol_PlotHistogram, ImVec4(0.278f, 0.549f, 0.749f, 1.0f));
    ImGui::ProgressBar(progress, ImVec2(-1.0f, 16.0f), progOverlay);
    ImGui::PopStyleColor();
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
        // Left Column: Real Project File Tree (250px)
        ImGui::BeginChild("##ScriptTree", ImVec2(250, 0), true);
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.35f, 0.70f, 0.95f, 1.0f));
        ImGui::Text("PROJECT FILES");
        ImGui::PopStyleColor();
        ImGui::SameLine();
        if (ImGui::SmallButton("Refresh")) RefreshProjectFiles();
        ImGui::SameLine();
        if (ImGui::SmallButton("+ New")) {
            std::filesystem::path scriptsDir = m_projectRoot / "Scripts";
            std::error_code ec;
            std::filesystem::create_directories(scriptsDir, ec);
            int idx = 1;
            std::filesystem::path candidate;
            do {
                candidate = scriptsDir / ("CustomScript" + std::to_string(idx++) + ".hpp");
            } while (std::filesystem::exists(candidate) && idx < 100);
            std::ofstream out(candidate, std::ios::binary);
            if (out.is_open()) {
                out << "#pragma once\n\n"
                    << "inline void OnScriptUpdate(uint64_t entityId, float dt) {\n"
                    << "    // Move, animate, or trigger AKIRA audio via C-ABI\n"
                    << "}\n";
                out.close();
                RefreshProjectFiles();
                OpenFileInScriptWorkspace(candidate);
                PushLog("Created script: " + candidate.generic_string(), 0);
            }
        }
        ImGui::Separator();

        static char scriptFilter[64]{};
        ImGui::SetNextItemWidth(-1);
        ImGui::InputTextWithHint("##ScriptFileFilter", "Filter scripts...", scriptFilter, sizeof(scriptFilter));
        std::string filterLower = scriptFilter;
        std::transform(filterLower.begin(), filterLower.end(), filterLower.begin(), ::tolower);

        for (const auto& entry : m_projectFiles) {
            if (entry.extension != ".hpp" && entry.extension != ".cpp" && entry.extension != ".cs" &&
                entry.extension != ".scene" && entry.extension != ".akira" &&
                entry.extension != ".godot" && entry.extension != ".json") {
                continue;
            }
            if (!filterLower.empty()) {
                std::string relLower = entry.relativePath;
                std::transform(relLower.begin(), relLower.end(), relLower.begin(), ::tolower);
                if (relLower.find(filterLower) == std::string::npos) continue;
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
        std::string title = m_openScriptPath.empty() ? "No file open" : m_openScriptPath.filename().string();
        if (m_scriptDirty) title += " *";

        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.85f, 0.65f, 0.25f, 1.0f));
        ImGui::TextUnformatted(title.c_str());
        ImGui::PopStyleColor();

        size_t lineCount = 1 + static_cast<size_t>(std::count(m_scriptEditBuffer.begin(), m_scriptEditBuffer.end(), '\n'));
        ImGui::SameLine();
        ImGui::TextDisabled("(%zu lines, %zu bytes)", lineCount, m_scriptEditBuffer.size());

        auto saveCurrentScript = [&]() {
            if (m_openScriptPath.empty()) return;
            std::ofstream out(m_openScriptPath, std::ios::binary);
            if (out.is_open()) {
                out.write(m_scriptEditBuffer.data(), static_cast<std::streamsize>(m_scriptEditBuffer.size()));
                m_scriptDirty = false;
                PushLog("Saved file: " + m_openScriptPath.string(), 0);
            } else {
                PushLog("Failed to save file: " + m_openScriptPath.string(), 2);
            }
        };

        float edW = ImGui::GetWindowWidth();
        ImGui::SameLine(std::max(340.0f, edW - 180.0f));
        ImGui::BeginDisabled(m_openScriptPath.empty());
        if (ImGui::SmallButton("Save (Ctrl+S)")) {
            saveCurrentScript();
        }
        ImGui::SameLine();
        ImGui::BeginDisabled(!m_scriptDirty);
        if (ImGui::SmallButton("Revert")) {
            OpenFileInScriptWorkspace(m_openScriptPath);
        }
        ImGui::EndDisabled();
        ImGui::EndDisabled();

        if (!m_openScriptPath.empty() && io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_S)) {
            saveCurrentScript();
        }

        // Quick AKIRA C-ABI Snippet Strip
        ImGui::BeginDisabled(m_openScriptPath.empty());
        ImGui::TextDisabled("Snippets:");
        ImGui::SameLine();
        auto appendSnippet = [&](const char* btnLabel, const char* codeSnippet) {
            if (ImGui::SmallButton(btnLabel)) {
                if (!m_scriptEditBuffer.empty() && m_scriptEditBuffer.back() != '\n') {
                    m_scriptEditBuffer += '\n';
                }
                m_scriptEditBuffer += codeSnippet;
                m_scriptDirty = true;
            }
        };
        appendSnippet("+ Lifecycle", "void OnCreate() override {}\nvoid OnUpdate(float dt) override {}\n");
        ImGui::SameLine();
        appendSnippet("+ Move", "Akira_Entity_SetPosition(id, x + speed * dt, y);\n");
        ImGui::SameLine();
        appendSnippet("+ FindTag", "uint64_t player = Akira_Entity_FindByTag(\"Player\");\n");
        ImGui::SameLine();
        appendSnippet("+ PlaySFX", "Akira_Audio_PlayEffect(0); // 0=Jump,1=Collect,2=Hazard,3=Win\n");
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
