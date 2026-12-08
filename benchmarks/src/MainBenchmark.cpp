#include "akira/core/Log.hpp"
#include "akira/core/Math.hpp"
#include "akira/core/Time.hpp"
#include "akira/core/Profiler.hpp"
#include "akira/core/json.hpp"
#include "akira/platform/Window.hpp"
#include "akira/rhi/OpenGL.hpp"
#include "akira/rhi/Texture.hpp"
#include "akira/renderer/SpriteRenderer.hpp"

#include <chrono>
#include <filesystem>
#include <iostream>
#include <fstream>
#include <vector>
#include <random>

using namespace akira;
using json = nlohmann::ordered_json;

struct BenchmarkSprite {
    core::Vec2 position;
    core::Vec2 velocity;
    core::Vec2 size;
    core::Color4 color;
};

int main() {
    core::Logger::Info("=================================================");
    core::Logger::Info("AKIRA Engine — Standardized Performance Benchmark");
    core::Logger::Info("Standard: PERFORMANCE_AND_LIGHTWEIGHTNESS.md");
    core::Logger::Info("=================================================");

    auto startTime = std::chrono::high_resolution_clock::now();

    // 1. Initialize Window
    platform::WindowConfig config;
    config.title = "AKIRA Performance Benchmark";
    config.width = 1280;
    config.height = 720;
    config.vsync = false; // Disable VSync to measure true maximum rendering throughput

    platform::Window window(config);
    if (!window.Initialize()) return 1;

    // 2. Initialize OpenGL Core Context
    HGLRC glContext = nullptr;
    if (!rhi::CreateOpenGLCoreContext(window.GetHDC(), glContext, 3, 3)) return 1;

    // 3. Initialize Sprite Renderer
    renderer::SpriteRenderer renderer;
    if (!renderer.Initialize()) return 1;

    rhi::Texture2D heroTexture = rhi::Texture2D::CreateProceduralCharacter();

    auto firstFrameTime = std::chrono::high_resolution_clock::now();
    double startupMs = std::chrono::duration<double, std::milli>(firstFrameTime - startTime).count();

    core::MemoryStats initialMem = core::Profiler::GetProcessMemory();
    core::Logger::Info("Engine Startup Time: {:.2f} ms | Initial RAM: {:.2f} MB", startupMs, initialMem.WorkingSetMB());

    // 4. Setup Stress Benchmark Configurations
    std::vector<uint32_t> spriteCounts = {1000, 5000};
    json benchmarkResults;
    benchmarkResults["benchmark_name"] = "AKIRA 2D Sprite & Memory Benchmark";
    benchmarkResults["engine_version"] = "0.1.0";
    benchmarkResults["compiler"] = "MinGW-w64 GCC 16.2.0";
    benchmarkResults["graphics_api"] = "OpenGL 3.3 Core";
    benchmarkResults["startup_time_ms"] = startupMs;
    benchmarkResults["initial_ram_mb"] = initialMem.WorkingSetMB();

    json runsJson = json::array();

    std::mt19937 rng(42); // Deterministic seed for reproducible benchmarks
    std::uniform_real_distribution<float> posX(-600.0f, 600.0f);
    std::uniform_real_distribution<float> posY(-320.0f, 320.0f);
    std::uniform_real_distribution<float> vel(-150.0f, 150.0f);

    for (uint32_t count : spriteCounts) {
        core::Logger::Info("Running stress test with {} dynamic sprites...", count);

        std::vector<BenchmarkSprite> sprites;
        sprites.reserve(count);
        for (uint32_t i = 0; i < count; ++i) {
            sprites.push_back({
                {posX(rng), posY(rng)},
                {vel(rng), vel(rng)},
                {24.0f, 24.0f},
                core::Color4{0.2f + 0.8f * (float)(i % 10) / 10.0f, 0.4f + 0.6f * (float)((i + 3) % 10) / 10.0f, 0.8f, 1.0f}
            });
        }

        core::Profiler profiler;
        core::Timer timer;
        constexpr uint32_t benchmarkFrames = 120; // 120 frames per run

        while (window.PollEvents() && timer.FrameCount() < benchmarkFrames) {
            auto frameStart = std::chrono::high_resolution_clock::now();
            float dt = timer.Tick();
            if (dt <= 0.0f) dt = 0.016f;

            // Update sprite physics & screen bounce
            for (auto& s : sprites) {
                s.position += s.velocity * dt;
                if (s.position.x < -600.0f || s.position.x > 600.0f) s.velocity.x = -s.velocity.x;
                if (s.position.y < -320.0f || s.position.y > 320.0f) s.velocity.y = -s.velocity.y;
            }

            // Render Pass
            renderer.SetViewport(window.GetWidth(), window.GetHeight());
            core::Mat4 projection = core::Mat4::Orthographic(-640.0f, 640.0f, -360.0f, 360.0f, -1.0f, 1.0f);

            renderer.Clear(core::Color4::AkiraDark());
            renderer.Begin(projection);

            for (const auto& s : sprites) {
                renderer.DrawSprite(s.position, s.size, heroTexture, s.color);
            }

            renderer.End();
            window.SwapBuffers();

            auto frameEnd = std::chrono::high_resolution_clock::now();
            double fTimeMs = std::chrono::duration<double, std::milli>(frameEnd - frameStart).count();
            profiler.RecordFrameTime(fTimeMs);
        }

        core::MemoryStats runMem = core::Profiler::GetProcessMemory();
        core::FrameTimeStats fStats = profiler.ComputeStats();

        core::Logger::Info("Result for {} sprites: Mean: {:.2f} ms ({:.1f} FPS) | P95: {:.2f} ms | Working Set RAM: {:.2f} MB",
                           count, fStats.meanMs, fStats.averageFps, fStats.p95Ms, runMem.WorkingSetMB());

        json runObj;
        runObj["sprite_count"] = count;
        runObj["frame_count"] = fStats.sampleCount;
        runObj["mean_frame_time_ms"] = fStats.meanMs;
        runObj["min_frame_time_ms"] = fStats.minMs;
        runObj["max_frame_time_ms"] = fStats.maxMs;
        runObj["p95_frame_time_ms"] = fStats.p95Ms;
        runObj["p99_frame_time_ms"] = fStats.p99Ms;
        runObj["average_fps"] = fStats.averageFps;
        runObj["working_set_ram_mb"] = runMem.WorkingSetMB();
        runObj["peak_ram_mb"] = runMem.PeakWorkingSetMB();

        runsJson.push_back(runObj);
    }

    benchmarkResults["runs"] = runsJson;

    // 5. Save Benchmark Report JSON
    std::filesystem::create_directories("benchmarks");
    std::ofstream reportFile("benchmarks/akira_benchmark_report.json");
    if (reportFile.is_open()) {
        reportFile << benchmarkResults.dump(4);
        core::Logger::Info("Saved benchmark report to: benchmarks/akira_benchmark_report.json");
    }

    // Teardown
    heroTexture.Destroy();
    renderer.Shutdown();
    rhi::DestroyOpenGLContext(window.GetHDC(), glContext);
    window.Close();

    core::Logger::Info("AKIRA Benchmark completed successfully.");
    return 0;
}

