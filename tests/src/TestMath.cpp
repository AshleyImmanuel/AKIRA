#include "akira/core/Math.hpp"
#include "akira/core/Log.hpp"
#include <iostream>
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

    Logger::Info("TestMatrixProjection passed.");
}

void TestColor() {
    Color4 c = Color4::White();
    Expect(c.r == 1.0f && c.g == 1.0f && c.b == 1.0f && c.a == 1.0f, "Color White check failed");

    Color4 dark = Color4::AkiraDark();
    Expect(dark.a == 1.0f, "Color Dark alpha failed");

    Logger::Info("TestColor passed.");
}

int main() {
    Logger::Info("Running AkiraCore Unit Tests...");
    TestVectorMath();
    TestMatrixProjection();
    TestColor();
    Logger::Info("All AkiraCore unit tests PASSED.");
    return 0;
}
