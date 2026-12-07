#include "akira/core/ProjectExporter.hpp"
#include "akira/core/Log.hpp"
#include <iostream>
#include <cstdlib>

using namespace akira::core;

static void Expect(bool condition, const char* msg) {
    if (!condition) {
        Logger::Error("Exporter Test Assertion Failed: {}", msg);
        std::exit(1);
    }
}

int main() {
    Logger::Info("Running ProjectExporter Unit Tests...");

    ExportConfig cfg;
    cfg.gameTitle = "First Steps";
    cfg.projectPath = "projects/FirstSteps";
    cfg.outputDir = "exports/FirstSteps_Windows";
    cfg.runtimeExecutablePath = "build/bin/AkiraVerticalSlice.exe";
    cfg.startSceneRelative = "Scenes/FirstSteps.scene";
    cfg.windowWidth = 960;
    cfg.windowHeight = 540;

    bool exportOk = ProjectExporter::ExportWindowsBuild(cfg);
    Expect(exportOk, "Exporting project should succeed");

    bool valid = ProjectExporter::ValidateExportPackage(cfg.outputDir);
    Expect(valid, "Exported package validation should pass");

    Logger::Info("All ProjectExporter unit tests PASSED.");
    return 0;
}
