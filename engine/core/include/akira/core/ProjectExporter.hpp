#pragma once

#include <filesystem>
#include <string>
#include <string_view>

namespace akira::core {

struct ExportConfig {
    std::string gameTitle{"AKIRA Game"};
    std::filesystem::path projectPath;
    std::filesystem::path outputDir;
    std::filesystem::path runtimeExecutablePath;
    std::string startSceneRelative{"Scenes/FirstSteps.scene"};
    uint32_t windowWidth{960};
    uint32_t windowHeight{540};
    bool vsync{true};
};

class ProjectExporter {
public:
    static bool ExportWindowsBuild(const ExportConfig& config);
    static bool ValidateExportPackage(const std::filesystem::path& exportDir);
};

} // namespace akira::core
