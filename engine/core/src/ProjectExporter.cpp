#include "akira/core/ProjectExporter.hpp"
#include "akira/core/Log.hpp"
#include "akira/core/json.hpp"

#include <fstream>

using json = nlohmann::ordered_json;

namespace akira::core {

bool ProjectExporter::ExportWindowsBuild(const ExportConfig& config) {
    if (!std::filesystem::exists(config.projectPath)) {
        core::Logger::Error("Project path does not exist: {}", config.projectPath.string());
        return false;
    }

    std::filesystem::create_directories(config.outputDir);

    // 1. Copy required scenes
    auto srcScenes = config.projectPath / "Scenes";
    auto dstScenes = config.outputDir / "Scenes";
    if (std::filesystem::exists(srcScenes)) {
        std::filesystem::copy(srcScenes, dstScenes,
                              std::filesystem::copy_options::recursive | std::filesystem::copy_options::overwrite_existing);
    }

    // 2. Copy assets if present
    auto srcAssets = config.projectPath / "Assets";
    auto dstAssets = config.outputDir / "Assets";
    if (std::filesystem::exists(srcAssets)) {
        std::filesystem::copy(srcAssets, dstAssets,
                              std::filesystem::copy_options::recursive | std::filesystem::copy_options::overwrite_existing);
    }

    // 3. Copy standalone player binary if specified
    if (!config.runtimeExecutablePath.empty() && std::filesystem::exists(config.runtimeExecutablePath)) {
        auto dstExe = config.outputDir / (config.gameTitle + ".exe");
        std::filesystem::copy_file(config.runtimeExecutablePath, dstExe,
                                   std::filesystem::copy_options::overwrite_existing);
        core::Logger::Info("Bundled standalone executable to: {}", dstExe.string());
    }

    // 4. Write game_config.json
    json cfg;
    cfg["title"] = config.gameTitle;
    cfg["start_scene"] = config.startSceneRelative;
    cfg["window"] = {
        {"width", config.windowWidth},
        {"height", config.windowHeight},
        {"vsync", config.vsync}
    };
    cfg["engine_version"] = "0.1.0";

    std::ofstream cfgFile(config.outputDir / "game_config.json");
    if (!cfgFile.is_open()) {
        core::Logger::Error("Failed to write game_config.json");
        return false;
    }
    cfgFile << cfg.dump(4);

    core::Logger::Info("Successfully exported Windows game build to: {}", config.outputDir.string());
    return true;
}

bool ProjectExporter::ValidateExportPackage(const std::filesystem::path& exportDir) {
    if (!std::filesystem::exists(exportDir)) return false;

    bool hasConfig = std::filesystem::exists(exportDir / "game_config.json");
    bool hasScenes = std::filesystem::exists(exportDir / "Scenes");

    return hasConfig && hasScenes;
}

} // namespace akira::core
