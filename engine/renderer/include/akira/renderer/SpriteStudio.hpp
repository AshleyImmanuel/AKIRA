#pragma once

#include "akira/core/Math.hpp"
#include "akira/rhi/Texture.hpp"
#include <vector>
#include <cstdint>
#include <string>

namespace akira::renderer {

enum class DrawTool {
    Pencil,
    Eraser,
    Fill,
    EyeDropper
};

enum class StudioPreset {
    Circle,
    Gem,
    Crate,
    Tree,
    Rock,
    Cloud
};

class SpriteStudio {
public:
    SpriteStudio(uint32_t width = 16, uint32_t height = 16);

    void Resize(uint32_t width, uint32_t height);
    void Clear(const core::Color4& color = {0.0f, 0.0f, 0.0f, 0.0f});

    void SetPixel(uint32_t x, uint32_t y, const core::Color4& color);
    [[nodiscard]] core::Color4 GetPixel(uint32_t x, uint32_t y) const;

    void UseTool(DrawTool tool, uint32_t x, uint32_t y, const core::Color4& color);
    void FloodFill(uint32_t x, uint32_t y, const core::Color4& newColor);
    void GeneratePreset(StudioPreset preset, const core::Color4& primaryColor);

    void SetSymmetryHorizontal(bool enabled) { m_symmetryHorizontal = enabled; }
    [[nodiscard]] bool IsSymmetryHorizontal() const { return m_symmetryHorizontal; }

    [[nodiscard]] uint32_t GetWidth() const { return m_width; }
    [[nodiscard]] uint32_t GetHeight() const { return m_height; }
    [[nodiscard]] const std::vector<uint8_t>& GetRgbaData() const { return m_rgbaPixels; }

    // Creates an OpenGL GPU texture from the current canvas
    rhi::Texture2D ExportToTexture() const;

private:
    uint32_t m_width{16};
    uint32_t m_height{16};
    bool m_symmetryHorizontal{false};
    std::vector<uint8_t> m_rgbaPixels;
};

} // namespace akira::renderer

