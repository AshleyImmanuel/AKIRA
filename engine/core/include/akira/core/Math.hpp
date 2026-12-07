#pragma once

#include <cmath>
#include <array>

namespace akira::core {

struct Vec2 {
    float x{0.0f};
    float y{0.0f};

    constexpr Vec2() = default;
    constexpr Vec2(float in_x, float in_y) : x(in_x), y(in_y) {}

    constexpr Vec2 operator+(const Vec2& other) const { return {x + other.x, y + other.y}; }
    constexpr Vec2 operator-(const Vec2& other) const { return {x - other.x, y - other.y}; }
    constexpr Vec2 operator*(float scalar) const { return {x * scalar, y * scalar}; }
    constexpr Vec2 operator/(float scalar) const { return {x / scalar, y / scalar}; }

    Vec2& operator+=(const Vec2& other) { x += other.x; y += other.y; return *this; }
    Vec2& operator-=(const Vec2& other) { x -= other.x; y -= other.y; return *this; }
    Vec2& operator*=(float scalar) { x *= scalar; y *= scalar; return *this; }

    [[nodiscard]] float LengthSquared() const { return x * x + y * y; }
    [[nodiscard]] float Length() const { return std::sqrt(LengthSquared()); }

    [[nodiscard]] Vec2 Normalized() const {
        float len = Length();
        return len > 0.00001f ? Vec2{x / len, y / len} : Vec2{0.0f, 0.0f};
    }
};

struct Color4 {
    float r{1.0f};
    float g{1.0f};
    float b{1.0f};
    float a{1.0f};

    constexpr Color4() = default;
    constexpr Color4(float in_r, float in_g, float in_b, float in_a = 1.0f)
        : r(in_r), g(in_g), b(in_b), a(in_a) {}

    static constexpr Color4 White()  { return {1.0f, 1.0f, 1.0f, 1.0f}; }
    static constexpr Color4 Black()  { return {0.0f, 0.0f, 0.0f, 1.0f}; }
    static constexpr Color4 Red()    { return {1.0f, 0.2f, 0.2f, 1.0f}; }
    static constexpr Color4 Green()  { return {0.2f, 0.8f, 0.2f, 1.0f}; }
    static constexpr Color4 Blue()   { return {0.2f, 0.4f, 1.0f, 1.0f}; }
    static constexpr Color4 CornflowerBlue() { return {0.392f, 0.584f, 0.929f, 1.0f}; }
    static constexpr Color4 AkiraDark() { return {0.08f, 0.09f, 0.11f, 1.0f}; }
};

// Column-major 4x4 matrix for OpenGL (m[col][row])
struct Mat4 {
    std::array<float, 16> elements{
        1.0f, 0.0f, 0.0f, 0.0f,
        0.0f, 1.0f, 0.0f, 0.0f,
        0.0f, 0.0f, 1.0f, 0.0f,
        0.0f, 0.0f, 0.0f, 1.0f
    };

    static Mat4 Identity() {
        return Mat4{};
    }

    // 2D Orthographic projection: maps [left, right] to [-1, 1], [bottom, top] to [-1, 1]
    static Mat4 Orthographic(float left, float right, float bottom, float top, float nearVal = -1.0f, float farVal = 1.0f) {
        Mat4 result{};
        result.elements[0]  = 2.0f / (right - left);
        result.elements[5]  = 2.0f / (top - bottom);
        result.elements[10] = -2.0f / (farVal - nearVal);
        result.elements[12] = -(right + left) / (right - left);
        result.elements[13] = -(top + bottom) / (top - bottom);
        result.elements[14] = -(farVal + nearVal) / (farVal - nearVal);
        result.elements[15] = 1.0f;
        return result;
    }

    static Mat4 Translation(float tx, float ty, float tz = 0.0f) {
        Mat4 result = Identity();
        result.elements[12] = tx;
        result.elements[13] = ty;
        result.elements[14] = tz;
        return result;
    }

    static Mat4 Scale(float sx, float sy, float sz = 1.0f) {
        Mat4 result{};
        result.elements[0]  = sx;
        result.elements[5]  = sy;
        result.elements[10] = sz;
        result.elements[15] = 1.0f;
        return result;
    }

    static Mat4 RotationZ(float degrees) {
        constexpr float degToRad = 3.14159265358979323846f / 180.0f;
        float rad = degrees * degToRad;
        float c = std::cos(rad);
        float s = std::sin(rad);

        Mat4 result = Identity();
        result.elements[0] = c;
        result.elements[1] = s;
        result.elements[4] = -s;
        result.elements[5] = c;
        return result;
    }

    Mat4 operator*(const Mat4& other) const {
        Mat4 result{};
        for (int c = 0; c < 4; ++c) {
            for (int r = 0; r < 4; ++r) {
                float sum = 0.0f;
                for (int k = 0; k < 4; ++k) {
                    sum += elements[k * 4 + r] * other.elements[c * 4 + k];
                }
                result.elements[c * 4 + r] = sum;
            }
        }
        return result;
    }

    const float* Data() const { return elements.data(); }
};

} // namespace akira::core

