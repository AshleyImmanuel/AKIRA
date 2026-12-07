#include "akira/core/Math.hpp"
#include "akira/core/AssetManager.hpp"
#include "akira/core/Log.hpp"
#include <iostream>
#include <fstream>
#include <filesystem>
#include <cstdlib>

using namespace akira::core;

static void Expect(bool condition, const char* msg) {
    if (!condition) {
        Logger::Error("Test Assertion Failed: {}", msg);
        std::exit(1);
    }
}

void TestVectorMath() {
    Vec2 a{3.0f, 4.0f};
    Expect(std::abs(a.Length() - 5.0f) < 0.0001f, "Vector length must be 5.0");

    Vec2 norm = a.Normalized();
    Expect(std::abs(norm.Length() - 1.0f) < 0.0001f, "Normalized vector length must be 1.0");

    Vec2 b{1.0f, 2.0f};
    Vec2 c = a + b;
    Expect(c.x == 4.0f && c.y == 6.0f, "Vector addition failed");

    Logger::Info("TestVectorMath passed.");
}

void TestMatrixProjection() {
    Mat4 ortho = Mat4::Orthographic(-400.0f, 400.0f, -300.0f, 300.0f);
    Expect(ortho.elements[0] == 2.0f / 800.0f, "Ortho projection [0] failed");
    Expect(ortho.elements[5] == 2.0f / 600.0f, "Ortho projection [5] failed");
    Expect(ortho.elements[15] == 1.0f, "Ortho projection [15] failed");

    Mat4 trans = Mat4::Translation(10.0f, 20.0f, 0.0f);
    Expect(trans.elements[12] == 10.0f, "Translation x failed");
    Expect(trans.elements[13] == 20.0f, "Translation y failed");

    Mat4 rot90 = Mat4::RotationZ(90.0f);
    Expect(std::abs(rot90.elements[0]) < 0.0001f, "RotationZ(90) cos failed");
    Expect(std::abs(rot90.elements[1] - 1.0f) < 0.0001f, "RotationZ(90) sin failed");
    Expect(std::abs(rot90.elements[4] + 1.0f) < 0.0001f, "RotationZ(90) -sin failed");
    Expect(std::abs(rot90.elements[5]) < 0.0001f, "RotationZ(90) cos failed");

    Logger::Info("TestMatrixProjection passed.");
}

void TestColor() {
    Color4 c = Color4::White();
    Expect(c.r == 1.0f && c.g == 1.0f && c.b == 1.0f && c.a == 1.0f, "Color White check failed");

    Color4 dark = Color4::AkiraDark();
    Expect(dark.a == 1.0f, "Color Dark alpha failed");

    Logger::Info("TestColor passed.");
}

void TestAssetManager() {
    Expect(AssetManager::DeduceAssetType("hero.bmp") == AssetType::Texture, "BMP must deduce Texture");
    Expect(AssetManager::DeduceAssetType("PlayerController.hpp") == AssetType::Script, "HPP must deduce Script");
    Expect(AssetManager::DeduceAssetType("Coin.prefab") == AssetType::Prefab, "Prefab must deduce Prefab");

    std::filesystem::path tempProj = "tests_asset_temp";
    std::filesystem::remove_all(tempProj);

    AssetManager mgr;
    Expect(mgr.SetProjectRoot(tempProj), "SetProjectRoot should succeed");
    Expect(mgr.CreateProjectStructure(), "CreateProjectStructure should succeed");

    std::filesystem::path spritePath = tempProj / "Assets" / "hero.bmp";
    {
        std::ofstream f(spritePath, std::ios::binary);
        f << "BM";
    }
    mgr.RefreshRegistry();
    UUID id = mgr.GetAssetID("Assets/hero.bmp");
    Expect(id != UUID::Empty, "AssetManager should register newly added asset");
    Expect(mgr.SaveManifest(), "SaveManifest should succeed");

    AssetManager reloaded(tempProj);
    Expect(reloaded.GetAssetID("Assets/hero.bmp") == id, "Reloaded manifest must preserve UUID");

    std::filesystem::remove(spritePath);
    reloaded.RefreshRegistry();
    Expect(reloaded.GetAssetID("Assets/hero.bmp") == UUID::Empty, "RefreshRegistry should prune deleted assets");

    std::filesystem::remove_all(tempProj);
    Logger::Info("TestAssetManager passed.");
}

int main() {
    Logger::Info("Running AkiraCore Unit Tests...");
    TestVectorMath();
    TestMatrixProjection();
    TestColor();
    TestAssetManager();
    Logger::Info("All AkiraCore unit tests PASSED.");
    return 0;
}
