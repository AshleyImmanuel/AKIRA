#include "akira/renderer/SpriteStudio.hpp"
#include <algorithm>
#include <cmath>
#include <queue>

namespace akira::renderer {

SpriteStudio::SpriteStudio(uint32_t width, uint32_t height)
    : m_width(width), m_height(height), m_rgbaPixels(width * height * 4, 0) {}

void SpriteStudio::Resize(uint32_t width, uint32_t height) {
    m_width = width;
    m_height = height;
    m_rgbaPixels.assign(width * height * 4, 0);
}

void SpriteStudio::Clear(const core::Color4& color) {
    uint8_t r = static_cast<uint8_t>(color.r * 255.0f);
    uint8_t g = static_cast<uint8_t>(color.g * 255.0f);
    uint8_t b = static_cast<uint8_t>(color.b * 255.0f);
    uint8_t a = static_cast<uint8_t>(color.a * 255.0f);

    for (size_t i = 0; i < m_rgbaPixels.size(); i += 4) {
        m_rgbaPixels[i + 0] = r;
        m_rgbaPixels[i + 1] = g;
        m_rgbaPixels[i + 2] = b;
        m_rgbaPixels[i + 3] = a;
    }
}

void SpriteStudio::SetPixel(uint32_t x, uint32_t y, const core::Color4& color) {
    if (x >= m_width || y >= m_height) return;

    size_t idx = (y * m_width + x) * 4;
    m_rgbaPixels[idx + 0] = static_cast<uint8_t>(color.r * 255.0f);
    m_rgbaPixels[idx + 1] = static_cast<uint8_t>(color.g * 255.0f);
    m_rgbaPixels[idx + 2] = static_cast<uint8_t>(color.b * 255.0f);
    m_rgbaPixels[idx + 3] = static_cast<uint8_t>(color.a * 255.0f);

    if (m_symmetryHorizontal && x != (m_width - 1 - x)) {
        uint32_t symX = m_width - 1 - x;
        size_t symIdx = (y * m_width + symX) * 4;
        m_rgbaPixels[symIdx + 0] = m_rgbaPixels[idx + 0];
        m_rgbaPixels[symIdx + 1] = m_rgbaPixels[idx + 1];
        m_rgbaPixels[symIdx + 2] = m_rgbaPixels[idx + 2];
        m_rgbaPixels[symIdx + 3] = m_rgbaPixels[idx + 3];
    }
}

core::Color4 SpriteStudio::GetPixel(uint32_t x, uint32_t y) const {
    if (x >= m_width || y >= m_height) return {0.0f, 0.0f, 0.0f, 0.0f};

    size_t idx = (y * m_width + x) * 4;
    return {
        m_rgbaPixels[idx + 0] / 255.0f,
        m_rgbaPixels[idx + 1] / 255.0f,
        m_rgbaPixels[idx + 2] / 255.0f,
        m_rgbaPixels[idx + 3] / 255.0f
    };
}

void SpriteStudio::UseTool(DrawTool tool, uint32_t x, uint32_t y, const core::Color4& color) {
    switch (tool) {
        case DrawTool::Pencil:
            SetPixel(x, y, color);
            break;
        case DrawTool::Eraser:
            SetPixel(x, y, {0.0f, 0.0f, 0.0f, 0.0f});
            break;
        case DrawTool::Fill:
            FloodFill(x, y, color);
            break;
        case DrawTool::EyeDropper:
            // Color can be sampled via GetPixel
            break;
    }
}

void SpriteStudio::FloodFill(uint32_t startX, uint32_t startY, const core::Color4& newColor) {
    if (startX >= m_width || startY >= m_height) return;

    core::Color4 targetColor = GetPixel(startX, startY);
    if (std::abs(targetColor.r - newColor.r) < 0.01f &&
        std::abs(targetColor.g - newColor.g) < 0.01f &&
        std::abs(targetColor.b - newColor.b) < 0.01f &&
        std::abs(targetColor.a - newColor.a) < 0.01f) {
        return;
    }

    std::queue<std::pair<uint32_t, uint32_t>> queue;
    queue.push({startX, startY});

    auto matchesTarget = [&](uint32_t px, uint32_t py) {
        core::Color4 c = GetPixel(px, py);
        return (std::abs(c.r - targetColor.r) < 0.01f &&
                std::abs(c.g - targetColor.g) < 0.01f &&
                std::abs(c.b - targetColor.b) < 0.01f &&
                std::abs(c.a - targetColor.a) < 0.01f);
    };

    while (!queue.empty()) {
        auto [cx, cy] = queue.front();
        queue.pop();

        if (cx >= m_width || cy >= m_height) continue;
        if (!matchesTarget(cx, cy)) continue;

        SetPixel(cx, cy, newColor);

        if (cx > 0) queue.push({cx - 1, cy});
        if (cx + 1 < m_width) queue.push({cx + 1, cy});
        if (cy > 0) queue.push({cx, cy - 1});
        if (cy + 1 < m_height) queue.push({cx, cy + 1});
    }
}

rhi::Texture2D SpriteStudio::ExportToTexture() const {
    rhi::Texture2D texture;
    texture.LoadFromMemory(m_width, m_height, m_rgbaPixels, rhi::TextureFilter::Nearest);
    return texture;
}

void SpriteStudio::GeneratePreset(StudioPreset preset, const core::Color4& primaryColor) {
    if (m_width == 0 || m_height == 0) return;

    const bool prevSym = m_symmetryHorizontal;
    m_symmetryHorizontal = false;
    Clear({0.0f, 0.0f, 0.0f, 0.0f});

    const float cx = (static_cast<float>(m_width) - 1.0f) * 0.5f;
    const float cy = (static_cast<float>(m_height) - 1.0f) * 0.5f;
    const float rx = std::max(1.0f, static_cast<float>(m_width) * 0.42f);
    const float ry = std::max(1.0f, static_cast<float>(m_height) * 0.42f);

    for (uint32_t y = 0; y < m_height; ++y) {
        for (uint32_t x = 0; x < m_width; ++x) {
            float dx = (static_cast<float>(x) - cx) / rx;
            float dy = (static_cast<float>(y) - cy) / ry;

            switch (preset) {
                case StudioPreset::Circle: {
                    if (dx * dx + dy * dy <= 1.0f) {
                        SetPixel(x, y, primaryColor);
                    }
                    break;
                }
                case StudioPreset::Gem: {
                    float d = std::abs(dx) + std::abs(dy);
                    if (d <= 0.45f) {
                        SetPixel(x, y, {1.0f, 0.98f, 0.70f, 1.0f});
                    } else if (d <= 1.0f) {
                        SetPixel(x, y, {0.96f, 0.80f, 0.16f, 1.0f});
                    }
                    break;
                }
                case StudioPreset::Crate: {
                    bool border = (x == 0 || y == 0 || x + 1 == m_width || y + 1 == m_height);
                    bool diag = (x == y || x + y + 1 == m_width);
                    if (border || diag) {
                        SetPixel(x, y, {0.42f, 0.26f, 0.14f, 1.0f});
                    } else {
                        SetPixel(x, y, {0.68f, 0.46f, 0.25f, 1.0f});
                    }
                    break;
                }
                case StudioPreset::Tree: {
                    bool inTrunk = (std::abs(dx) <= 0.22f && dy >= 0.15f && dy <= 1.0f);
                    float canopyDist = dx * dx + (dy + 0.28f) * (dy + 0.28f);
                    if (canopyDist <= 0.52f) {
                        bool highlight = (dx < 0.0f && dy < -0.25f);
                        SetPixel(x, y, highlight ? core::Color4{0.34f, 0.80f, 0.44f, 1.0f}
                                                 : core::Color4{0.20f, 0.56f, 0.30f, 1.0f});
                    } else if (inTrunk) {
                        SetPixel(x, y, {0.46f, 0.29f, 0.16f, 1.0f});
                    }
                    break;
                }
                case StudioPreset::Rock: {
                    float d = dx * dx * 0.9f + (dy - 0.15f) * (dy - 0.15f) * 1.25f;
                    if (d <= 0.95f && y >= m_height / 4) {
                        bool top = (dy < 0.05f);
                        SetPixel(x, y, top ? core::Color4{0.58f, 0.62f, 0.68f, 1.0f}
                                           : core::Color4{0.38f, 0.42f, 0.48f, 1.0f});
                    }
                    break;
                }
                case StudioPreset::Cloud: {
                    auto inCircle = [&](float ox, float oy, float rad) {
                        float ax = dx - ox;
                        float ay = dy - oy;
                        return ax * ax + ay * ay <= rad * rad;
                    };
                    if (inCircle(-0.35f, 0.10f, 0.45f) ||
                        inCircle(0.0f, -0.10f, 0.55f) ||
                        inCircle(0.38f, 0.12f, 0.42f)) {
                        SetPixel(x, y, {0.93f, 0.96f, 1.0f, 1.0f});
                    }
                    break;
                }
            }
        }
    }

    m_symmetryHorizontal = prevSym;
}

} // namespace akira::renderer

