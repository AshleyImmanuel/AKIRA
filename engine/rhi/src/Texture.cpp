#include "akira/rhi/Texture.hpp"
#include "akira/core/Log.hpp"
#include <cmath>
#include <fstream>
#include <vector>

namespace akira::rhi {

Texture2D::~Texture2D() {
    Destroy();
}

Texture2D::Texture2D(Texture2D&& other) noexcept
    : m_rendererID(other.m_rendererID), m_width(other.m_width), m_height(other.m_height) {
    other.m_rendererID = 0;
    other.m_width = 0;
    other.m_height = 0;
}

Texture2D& Texture2D::operator=(Texture2D&& other) noexcept {
    if (this != &other) {
        Destroy();
        m_rendererID = other.m_rendererID;
        m_width = other.m_width;
        m_height = other.m_height;
        other.m_rendererID = 0;
        other.m_width = 0;
        other.m_height = 0;
    }
    return *this;
}

void Texture2D::Destroy() {
    if (m_rendererID != 0) {
        glDeleteTextures(1, &m_rendererID);
        m_rendererID = 0;
        m_width = 0;
        m_height = 0;
    }
}

bool Texture2D::LoadFromMemory(uint32_t width, uint32_t height, std::span<const uint8_t> rgbaPixels,
                               TextureFilter filter) {
    Destroy();

    m_width = width;
    m_height = height;

    glGenTextures(1, &m_rendererID);
    glBindTexture(GL_TEXTURE_2D, m_rendererID);

    GLint glFilter = (filter == TextureFilter::Nearest) ? GL_NEAREST : GL_LINEAR;
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, glFilter);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, glFilter);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgbaPixels.data());
    glBindTexture(GL_TEXTURE_2D, 0);

    core::Logger::Info("Loaded 2D Texture {}x{} (ID: {})", m_width, m_height, m_rendererID);
    return true;
}

bool Texture2D::DecodeBmpFile(const std::filesystem::path& filePath,
                              uint32_t& outWidth, uint32_t& outHeight,
                              std::vector<uint8_t>& outRgbaPixels) {
    std::ifstream f(filePath, std::ios::binary | std::ios::ate);
    if (!f.is_open()) return false;

    const std::streamsize fileSize = f.tellg();
    if (fileSize < 54) return false;
    f.seekg(0, std::ios::beg);

    std::vector<uint8_t> bytes(static_cast<size_t>(fileSize));
    if (!f.read(reinterpret_cast<char*>(bytes.data()), fileSize)) return false;

    if (bytes[0] != 'B' || bytes[1] != 'M') return false;

    auto readU16 = [&](size_t off) -> uint16_t {
        return static_cast<uint16_t>(bytes[off]) | (static_cast<uint16_t>(bytes[off + 1]) << 8);
    };
    auto readU32 = [&](size_t off) -> uint32_t {
        return static_cast<uint32_t>(bytes[off]) |
               (static_cast<uint32_t>(bytes[off + 1]) << 8) |
               (static_cast<uint32_t>(bytes[off + 2]) << 16) |
               (static_cast<uint32_t>(bytes[off + 3]) << 24);
    };
    auto readI32 = [&](size_t off) -> int32_t {
        return static_cast<int32_t>(readU32(off));
    };

    uint32_t pixelOffset = readU32(10);
    uint32_t dibSize = readU32(14);
    if (dibSize < 40 || pixelOffset > bytes.size()) return false;

    int32_t rawWidth = readI32(18);
    int32_t rawHeight = readI32(22);
    uint16_t planes = readU16(26);
    uint16_t bpp = readU16(28);
    uint32_t compression = readU32(30);

    if (planes != 1 || rawWidth <= 0 || rawHeight == 0) return false;
    if (bpp != 24 && bpp != 32) return false;
    if (compression != 0 && !(bpp == 32 && compression == 3)) return false;

    bool topDown = rawHeight < 0;
    uint32_t width = static_cast<uint32_t>(rawWidth);
    uint32_t height = static_cast<uint32_t>(topDown ? -rawHeight : rawHeight);
    if (width > 8192 || height > 8192) return false;

    size_t rowStride = ((static_cast<size_t>(width) * (bpp / 8) + 3) / 4) * 4;
    if (static_cast<size_t>(pixelOffset) + rowStride * height > bytes.size()) return false;

    outWidth = width;
    outHeight = height;
    outRgbaPixels.resize(static_cast<size_t>(width) * height * 4);

    for (uint32_t fileRow = 0; fileRow < height; ++fileRow) {
        uint32_t dstRow = topDown ? (height - 1 - fileRow) : fileRow;
        const uint8_t* srcRow = bytes.data() + pixelOffset + static_cast<size_t>(fileRow) * rowStride;
        uint8_t* dstPtr = outRgbaPixels.data() + static_cast<size_t>(dstRow) * width * 4;

        for (uint32_t x = 0; x < width; ++x) {
            size_t s = static_cast<size_t>(x) * (bpp / 8);
            size_t d = static_cast<size_t>(x) * 4;
            dstPtr[d + 0] = srcRow[s + 2];
            dstPtr[d + 1] = srcRow[s + 1];
            dstPtr[d + 2] = srcRow[s + 0];
            dstPtr[d + 3] = (bpp == 32) ? srcRow[s + 3] : 255;
        }
    }

    return true;
}

bool Texture2D::LoadFromBmpFile(const std::filesystem::path& filePath, TextureFilter filter) {
    uint32_t w = 0;
    uint32_t h = 0;
    std::vector<uint8_t> rgba;
    if (!DecodeBmpFile(filePath, w, h, rgba)) {
        core::Logger::Warn("Failed to decode BMP texture: {}", filePath.string());
        return false;
    }
    return LoadFromMemory(w, h, rgba, filter);
}

void Texture2D::Bind(uint32_t slot) const {
    if (m_rendererID) {
        glActiveTexture(GL_TEXTURE0 + slot);
        glBindTexture(GL_TEXTURE_2D, m_rendererID);
    }
}

void Texture2D::Unbind() const {
    glBindTexture(GL_TEXTURE_2D, 0);
}

Texture2D Texture2D::CreateProceduralCharacter() {
    constexpr uint32_t W = 16;
    constexpr uint32_t H = 16;
    std::vector<uint8_t> pixels(W * H * 4, 0); // Transparent black by default

    // Color palette
    auto setPixel = [&](uint32_t x, uint32_t y, uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255) {
        if (x < W && y < H) {
            // Invert Y so texture appears right-side up in standard UV coordinates
            uint32_t invertedY = (H - 1) - y;
            size_t idx = (invertedY * W + x) * 4;
            pixels[idx + 0] = r;
            pixels[idx + 1] = g;
            pixels[idx + 2] = b;
            pixels[idx + 3] = a;
        }
    };

    // 16x16 Pixel Art Character (Akira Hero Sprite)
    // Red headband: rows 2-3
    for (uint32_t x = 4; x <= 11; ++x) {
        setPixel(x, 2, 230, 40, 40);
        setPixel(x, 3, 200, 30, 30);
    }
    // Face / skin: rows 4-7
    for (uint32_t y = 4; y <= 7; ++y) {
        for (uint32_t x = 4; x <= 11; ++x) {
            setPixel(x, y, 255, 204, 153);
        }
    }
    // Eyes
    setPixel(6, 5, 20, 20, 30);
    setPixel(9, 5, 20, 20, 30);

    // Torso (Akira Cyan Jacket): rows 8-11
    for (uint32_t y = 8; y <= 11; ++y) {
        for (uint32_t x = 3; x <= 12; ++x) {
            setPixel(x, y, 40, 160, 220);
        }
    }
    // Belt: row 11
    for (uint32_t x = 4; x <= 11; ++x) {
        setPixel(x, 11, 240, 180, 40);
    }
    // Legs: rows 12-14
    for (uint32_t y = 12; y <= 14; ++y) {
        setPixel(5, y, 30, 40, 60);
        setPixel(6, y, 30, 40, 60);
        setPixel(9, y, 30, 40, 60);
        setPixel(10, y, 30, 40, 60);
    }
    // Boots: row 15
    for (uint32_t x = 4; x <= 6; ++x) setPixel(x, 15, 120, 60, 30);
    for (uint32_t x = 9; x <= 11; ++x) setPixel(x, 15, 120, 60, 30);

    Texture2D texture;
    texture.LoadFromMemory(W, H, pixels, TextureFilter::Nearest);
    return texture;
}

Texture2D Texture2D::CreateProceduralCheckerboard(uint32_t size, uint32_t checkSize) {
    std::vector<uint8_t> pixels(size * size * 4, 255);

    for (uint32_t y = 0; y < size; ++y) {
        for (uint32_t x = 0; x < size; ++x) {
            bool isEven = ((x / checkSize) + (y / checkSize)) % 2 == 0;
            size_t idx = (y * size + x) * 4;
            uint8_t colorVal = isEven ? 36 : 24;
            pixels[idx + 0] = colorVal;
            pixels[idx + 1] = colorVal + 4;
            pixels[idx + 2] = colorVal + 8;
            pixels[idx + 3] = 255;
        }
    }

    Texture2D texture;
    texture.LoadFromMemory(size, size, pixels, TextureFilter::Nearest);
    return texture;
}

} // namespace akira::rhi

