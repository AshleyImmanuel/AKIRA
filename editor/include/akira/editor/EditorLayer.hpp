#pragma once

#include "akira/scene/Scene.hpp"
#include "akira/scene/Entity.hpp"
#include "akira/scene/Prefab.hpp"
#include "akira/rhi/Texture.hpp"
#include "akira/renderer/SpriteRenderer.hpp"
#include "akira/renderer/SpriteStudio.hpp"
#include "akira/renderer/Tilemap.hpp"
#include "akira/renderer/Debugger.hpp"
#include "akira/academy/AcademyEngine.hpp"

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

#include <string>
#include <vector>
#include <deque>
#include <memory>
#include <filesystem>
#include <unordered_map>
#include <unordered_set>

struct ImFont;

namespace akira::editor {

enum class SimulationState {
    Edit = 0,
    Play,
    Paused
};

enum class WorkspaceMode {
    TwoD = 0,
    Script,
    Academy
};

enum class TransformTool {
    Select = 0,
    Move,
    Rotate,
    Scale
};

// Circular log buffer for the Console panel
struct LogEntry {
    std::string message;
    int level; // 0 = info, 1 = warn, 2 = error
    std::string timestamp;
};

struct ProjectFileEntry {
    std::filesystem::path fullPath;
    std::string relativePath;
    std::string filename;
    std::string extension;
};

class EditorLayer {
public:
    EditorLayer() = default;
    ~EditorLayer();

    bool Initialize(HWND hwnd);
    void Shutdown();

    void BeginFrame();
    void RenderUI(scene::Scene& activeScene, renderer::SpriteRenderer& renderer, float deltaTime);
    void EndFrame();

    void HandleInput(scene::Scene& activeScene, uint32_t viewportWidth, uint32_t viewportHeight);
    void RenderSceneBackdrop(renderer::SpriteRenderer& renderer, uint32_t vpW, uint32_t vpH);
    void RenderSceneEntities(scene::Scene& activeScene, renderer::SpriteRenderer& renderer);
    void RenderSceneGizmos(scene::Scene& activeScene, renderer::SpriteRenderer& renderer);

    void StartPlayMode(scene::Scene& activeScene);
    void StopPlayMode(scene::Scene& activeScene);

    void PushUndoSnapshot(scene::Scene& activeScene);
    void Undo(scene::Scene& activeScene);
    void Redo(scene::Scene& activeScene);
    [[nodiscard]] bool CanUndo() const { return !m_undoStack.empty(); }
    [[nodiscard]] bool CanRedo() const { return !m_redoStack.empty(); }

    void RefreshProjectFiles();
    void OpenFileInScriptWorkspace(const std::filesystem::path& filePath);

    [[nodiscard]] core::Mat4 GetCameraProjection(uint32_t viewportWidth, uint32_t viewportHeight) const;
    [[nodiscard]] core::Vec2 GetCameraPosition() const { return m_cameraPosition; }
    void SetCameraPosition(const core::Vec2& pos) { m_cameraPosition = pos; }
    [[nodiscard]] float GetCameraZoom() const { return m_cameraZoom; }
    void SetCameraZoom(float zoom) { m_cameraZoom = zoom; }
    void ResetCamera() { m_cameraPosition = {0.0f, 0.0f}; m_cameraZoom = 0.68f; }

    [[nodiscard]] SimulationState GetSimulationState() const { return m_simState; }
    void SetSimulationState(SimulationState state) { m_simState = state; }

    [[nodiscard]] bool IsPlayMode() const { return m_simState == SimulationState::Play; }
    [[nodiscard]] scene::Entity GetSelectedEntity() const { return m_selectedEntity; }
    void SetSelectedEntity(scene::Entity entity) { m_selectedEntity = entity; }

    [[nodiscard]] float GetLeftPanelWidth() const { return m_leftPanelWidth; }
    [[nodiscard]] float GetRightPanelWidth() const { return m_rightPanelWidth; }
    [[nodiscard]] float GetBottomPanelHeight() const { return m_bottomCollapsed ? 32.0f : m_bottomPanelHeight; }
    [[nodiscard]] float GetTopOffset() const { return 60.0f; }
    [[nodiscard]] float GetViewportToolstripHeight() const { return 30.0f; }
    [[nodiscard]] float GetStatusBarHeight() const { return 24.0f; }
    [[nodiscard]] WorkspaceMode GetCurrentWorkspace() const { return m_currentWorkspace; }

    static void PushLog(const std::string& msg, int level = 0);

private:
    void SetupAkiraTheme();

    // Main layout regions
    void RenderMenuBar(scene::Scene& activeScene);
    void RenderToolbar(scene::Scene& activeScene);
    void RenderViewportToolstrip(scene::Scene& activeScene, float x, float y, float width);
    void RenderLeftPanel(scene::Scene& activeScene);
    void RenderRightPanel(scene::Scene& activeScene);
    void RenderBottomPanel(scene::Scene& activeScene);
    void RenderViewportOverlay(float deltaTime);

    // Sub-panels
    void RenderHierarchyPanel(scene::Scene& activeScene);
    void RenderInspectorPanel(scene::Scene& activeScene);
    void RenderConsolePanel();
    void RenderAssetBrowserPanel(scene::Scene& activeScene);
    void RenderSpriteStudioPanel();
    void RenderTileStudioPanel(scene::Scene& activeScene);
    void RenderAcademyPanel();
    void RenderScriptWorkspace();
    void RenderAcademyWorkspace();

    // Helpers
    const char* GetEntityIcon(scene::Entity& entity);
    const rhi::Texture2D* ResolveTextureAsset(const std::string& textureAssetId);
    scene::Entity DuplicateEntity(scene::Scene& activeScene, scene::Entity source);
    bool IsEntityHidden(uint64_t uuid) const { return m_hiddenEntities.find(uuid) != m_hiddenEntities.end(); }
    bool IsEntityLocked(uint64_t uuid) const { return m_lockedEntities.find(uuid) != m_lockedEntities.end(); }
    void SaveActiveScene(scene::Scene& activeScene);
    void LoadSceneFromPath(scene::Scene& activeScene, const std::filesystem::path& scenePath);

    SimulationState m_simState{SimulationState::Edit};
    WorkspaceMode m_currentWorkspace{WorkspaceMode::TwoD};
    TransformTool m_transformTool{TransformTool::Select};
    scene::Entity m_selectedEntity;
    std::string m_sceneSnapshot;

    // Undo / Redo history
    std::vector<std::string> m_undoStack;
    std::vector<std::string> m_redoStack;
    bool m_isDraggingEntity{false};
    core::Vec2 m_dragStartWorld{0.0f, 0.0f};
    core::Vec2 m_dragStartPos{0.0f, 0.0f};
    core::Vec2 m_dragStartScale{1.0f, 1.0f};
    float m_dragStartRot{0.0f};
    std::string m_dragPreSnapshot;

    // Camera & Viewport state
    core::Vec2 m_cameraPosition{0.0f, 0.0f};
    float m_cameraZoom{0.68f};
    bool m_showGrid{true};
    bool m_showSafeFrame{true};
    bool m_showColliders{true};
    bool m_snapEnabled{false};
    float m_snapStep{16.0f};
    renderer::Debugger m_debugger;

    // Layout proportions (pixels)
    float m_leftPanelWidth{260.0f};
    float m_rightPanelWidth{320.0f};
    float m_bottomPanelHeight{195.0f};
    bool m_bottomCollapsed{false};
    bool m_sceneDirty{false};
    std::unordered_set<uint64_t> m_hiddenEntities;
    std::unordered_set<uint64_t> m_lockedEntities;

    // Bottom panel active tab
    int m_bottomTab{0}; // 0=Console, 1=SpriteStudio, 2=Academy

    // Search filters
    char m_hierarchyFilter[64]{""};
    char m_inspectorFilter[64]{""};
    char m_fileFilter[64]{""};
    char m_consoleFilter[64]{""};
    int m_consoleLevelFilter{0}; // 0=All, 1=Info, 2=Warn, 3=Error

    // Cursor tracking
    float m_cursorWorldX{0.0f};
    float m_cursorWorldY{0.0f};

    // Fonts
    ImFont* m_fontRegular{nullptr};
    ImFont* m_fontBold{nullptr};
    ImFont* m_fontCode{nullptr};

    // Procedural & Project Assets
    rhi::Texture2D m_heroTexture;
    std::unordered_map<std::string, rhi::Texture2D> m_textureCache;

    // Sprite Studio state
    renderer::SpriteStudio m_spriteStudio{16, 16};
    renderer::DrawTool m_studioTool{renderer::DrawTool::Pencil};
    bool m_studioSymmetry{false};
    core::Color4 m_studioDrawColor{1.0f, 1.0f, 1.0f, 1.0f};
    char m_studioExportName[64]{"custom_sprite.bmp"};

    // FileSystem & Script Workspace state
    std::filesystem::path m_projectRoot{"projects/FirstSteps"};
    std::filesystem::path m_activeScenePath{"projects/FirstSteps/Scenes/FirstSteps.scene"};
    char m_newProjectName[64]{"MyPlatformer"};
    std::vector<ProjectFileEntry> m_projectFiles;
    std::filesystem::path m_openScriptPath;
    std::string m_scriptEditBuffer;
    bool m_scriptDirty{false};

    // Tile Studio state
    renderer::Tilemap m_tilemap{16, 6, 32.0f};
    int m_tileBrush{1}; // 0=Erase, 1=Ground, 2=Hazard, 3=Collectible
    core::Vec2 m_tilemapOrigin{-256.0f, -160.0f};

    // Academy UI state
    academy::AcademyEngine m_academy;
    char m_academySearch[64]{""};
    bool m_academyBookmarksOnly{false};

    bool m_initialized{false};
    float m_fps{0.0f};
    float m_ramMB{0.0f};

    static std::deque<LogEntry> s_logBuffer;
};

} // namespace akira::editor
