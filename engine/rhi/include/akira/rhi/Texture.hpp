#pragma once

#include "akira/rhi/OpenGL.hpp"
#include <cstdint>
#include <filesystem>
#include <span>
#include <vector>

namespace akira::rhi {

enum class TextureFilter {
    Nearest,
    Linear
};

class Texture2D {
public:
    Texture2D() = default;
    ~Texture2D();

    Texture2D(const Texture2D&) = delete;
    Texture2D& operator=(const Texture2D&) = delete;

    Texture2D(Texture2D&& other) noexcept;
    Texture2D& operator=(Texture2D&& other) noexcept;

    bool LoadFromMemory(uint32_t width, uint32_t height, std::span<const uint8_t> rgbaPixels,
                        TextureFilter filter = TextureFilter::Nearest);
    bool LoadFromBmpFile(const std::filesystem::path& filePath,
                         TextureFilter filter = TextureFilter::Nearest);

    // Decodes a 24-bit or 32-bit uncompressed BMP into bottom-up RGBA pixels (OpenGL layout).
    static bool DecodeBmpFile(const std::filesystem::path& filePath,
                              uint32_t& outWidth, uint32_t& outHeight,
                              std::vector<uint8_t>& outRgbaPixels);
    void Bind(uint32_t slot = 0) const;
    void Unbind() const;
    void Destroy();

    [[nodiscard]] GLuint GetRendererID() const { return m_rendererID; }
    [[nodiscard]] uint32_t GetWidth() const { return m_width; }
    [[nodiscard]] uint32_t GetHeight() const { return m_height; }
    [[nodiscard]] bool IsValid() const { return m_rendererID != 0; }

    // Generates a procedural 16x16 pixel-art character sprite
    static Texture2D CreateProceduralCharacter();
    // Generates a procedural 32x32 checkerboard tile pattern
    static Texture2D CreateProceduralCheckerboard(uint32_t size = 32, uint32_t checkSize = 4);

private:
    GLuint m_rendererID{0};
    uint32_t m_width{0};
    uint32_t m_height{0};
};

} // namespace akira::rhi

