#include "akira/renderer/SpriteStudio.hpp"
#include "akira/renderer/Tilemap.hpp"
#include "akira/renderer/Animation.hpp"
#include "akira/core/Log.hpp"

#include <cmath>
#include <cstdlib>
#include <string>
#include <vector>

using namespace akira;

static void Expect(bool condition, const char* msg) {
    if (!condition) {
        core::Logger::Error("Renderer Test Assertion Failed: {}", msg);
        std::exit(1);
    }
}

static bool ColorNear(const core::Color4& a, const core::Color4& b) {
    return std::abs(a.r - b.r) < 0.02f &&
           std::abs(a.g - b.g) < 0.02f &&
           std::abs(a.b - b.b) < 0.02f &&
           std::abs(a.a - b.a) < 0.02f;
}

void TestSpriteStudio() {
    renderer::SpriteStudio studio(8, 8);
    studio.SetSymmetryHorizontal(true);

    core::Color4 red{1.0f, 0.0f, 0.0f, 1.0f};
    studio.UseTool(renderer::DrawTool::Pencil, 1, 2, red);
    Expect(ColorNear(studio.GetPixel(1, 2), red), "Pencil pixel must match draw color");
    Expect(ColorNear(studio.GetPixel(6, 2), red), "Horizontal symmetry must mirror pixel at x=6");

    studio.UseTool(renderer::DrawTool::Eraser, 1, 2, red);
    Expect(studio.GetPixel(1, 2).a < 0.01f, "Eraser must clear pixel alpha");
    Expect(studio.GetPixel(6, 2).a < 0.01f, "Eraser with symmetry must clear mirrored pixel");

    core::Color4 blue{0.0f, 0.2f, 1.0f, 1.0f};
    studio.SetSymmetryHorizontal(false);
    studio.UseTool(renderer::DrawTool::Fill, 0, 0, blue);
    Expect(ColorNear(studio.GetPixel(4, 4), blue), "FloodFill should fill empty canvas region");

    studio.Resize(16, 16);
    studio.GeneratePreset(renderer::StudioPreset::Circle, red);
    Expect(ColorNear(studio.GetPixel(8, 8), red), "Circle preset must fill center pixel");
    Expect(studio.GetPixel(0, 0).a < 0.01f, "Circle preset corners must remain transparent");

    studio.GeneratePreset(renderer::StudioPreset::Tree, blue);
    Expect(studio.GetPixel(8, 14).a > 0.9f, "Tree preset must generate trunk at bottom center");
}

void TestTilemap() {
    renderer::Tilemap map(4, 4, 32.0f);
    map.SetTile(0, 0, {1, true, false, false});  // Ground
    map.SetTile(1, 0, {2, false, true, false});  // Hazard
    map.SetTile(2, 1, {3, false, false, true});  // Collectible

    auto defs = map.GetColliderDefs({0.0f, 0.0f});
    Expect(defs.size() == 3, "Tilemap should generate 3 collider definitions");
    Expect(defs[0].tag == "Ground" && !defs[0].isTrigger, "Solid tile must generate Ground collider");
    Expect(defs[1].tag == "Hazard" && defs[1].isTrigger, "Hazard tile must generate trigger");
    Expect(defs[2].tag == "Collectible" && defs[2].isTrigger, "Collectible tile must generate trigger");

    map.Clear();
    Expect(map.GetColliderDefs({0.0f, 0.0f}).empty(), "Cleared tilemap should produce no colliders");
}

void TestAnimationPlayer() {
    renderer::AnimationClip run("Run", false);
    run.AddFrame({{0.0f, 0.0f}, {0.5f, 1.0f}, 0.1f, "step_left"});
    run.AddFrame({{0.5f, 0.0f}, {1.0f, 1.0f}, 0.1f, "step_right"});

    renderer::AnimationPlayer player;
    player.AddClip(run);

    std::vector<std::string> events;
    player.SetEventCallback([&](const std::string& ev) { events.push_back(ev); });

    Expect(player.Play("Run"), "Playing registered clip must succeed");
    Expect(player.IsPlaying(), "Player should be active after Play()");
    Expect(events.size() == 1 && events[0] == "step_left", "First frame event should fire immediately");

    player.Update(0.11f);
    Expect(events.size() == 2 && events[1] == "step_right", "Second frame event should fire after 0.11s");
    Expect(player.IsPlaying(), "Non-looping clip should still be on last frame");

    player.Update(0.11f);
    Expect(!player.IsPlaying(), "Non-looping clip should stop after last frame");
}

int main() {
    core::Logger::Info("Running AkiraRenderer Unit Tests...");
    TestSpriteStudio();
    TestTilemap();
    TestAnimationPlayer();
    core::Logger::Info("All AkiraRenderer unit tests PASSED.");
    return 0;
}
