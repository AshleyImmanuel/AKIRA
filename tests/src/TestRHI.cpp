#include "akira/rhi/Texture.hpp"
#include "akira/core/Log.hpp"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <vector>

using namespace akira;

static void Expect(bool condition, const char* msg) {
    if (!condition) {
        core::Logger::Error("RHI Test Assertion Failed: {}", msg);
        std::exit(1);
    }
}

static bool WriteTestBmp32(const std::filesystem::path& outPath, uint32_t width, uint32_t height,
                           const std::vector<uint8_t>& rgbaPixels) {
    std::ofstream f(outPath, std::ios::binary);
    if (!f.is_open()) return false;

    uint32_t pixelDataSize = width * height * 4;
    uint32_t fileSize = 54 + pixelDataSize;

    auto writeU16 = [&](uint16_t v) {
        uint8_t b[2] = {static_cast<uint8_t>(v & 0xFF), static_cast<uint8_t>((v >> 8) & 0xFF)};
        f.write(reinterpret_cast<const char*>(b), 2);
    };
    auto writeU32 = [&](uint32_t v) {
        uint8_t b[4] = {static_cast<uint8_t>(v & 0xFF), static_cast<uint8_t>((v >> 8) & 0xFF),
                        static_cast<uint8_t>((v >> 16) & 0xFF), static_cast<uint8_t>((v >> 24) & 0xFF)};
        f.write(reinterpret_cast<const char*>(b), 4);
    };

    f.write("BM", 2);
    writeU32(fileSize);
    writeU16(0);
    writeU16(0);
    writeU32(54);

    writeU32(40);
    writeU32(width);
    writeU32(height);
    writeU16(1);
    writeU16(32);
    writeU32(0);
    writeU32(pixelDataSize);
    writeU32(2835);
    writeU32(2835);
    writeU32(0);
    writeU32(0);

    // Bottom-to-top BGRA rows
    for (uint32_t y = 0; y < height; ++y) {
        for (uint32_t x = 0; x < width; ++x) {
            size_t idx = (static_cast<size_t>(y) * width + x) * 4;
            uint8_t bgra[4] = {rgbaPixels[idx + 2], rgbaPixels[idx + 1], rgbaPixels[idx + 0], rgbaPixels[idx + 3]};
            f.write(reinterpret_cast<const char*>(bgra), 4);
        }
    }
    return true;
}

int main() {
    core::Logger::Info("Running AkiraRHI BMP Decoder Unit Tests...");

    std::filesystem::path tempDir = "tests_rhi_temp";
    std::filesystem::create_directories(tempDir);

    // 2x2 bottom-up RGBA image: (0,0)=Red, (1,0)=Green, (0,1)=Blue, (1,1)=White
    std::vector<uint8_t> expected = {
        255, 0,   0,   255,
        0,   255, 0,   255,
        0,   0,   255, 255,
        255, 255, 255, 128
    };

    std::filesystem::path validBmp = tempDir / "test_2x2.bmp";
    Expect(WriteTestBmp32(validBmp, 2, 2, expected), "Failed to write test BMP");

    uint32_t w = 0, h = 0;
    std::vector<uint8_t> decoded;
    Expect(rhi::Texture2D::DecodeBmpFile(validBmp, w, h, decoded), "DecodeBmpFile should succeed on valid 32-bit BMP");
    Expect(w == 2 && h == 2, "Decoded BMP dimensions must be 2x2");
    Expect(decoded == expected, "Decoded RGBA pixels must match input exactly");

    // Corrupted / truncated file check
    std::filesystem::path badBmp = tempDir / "corrupt.bmp";
    {
        std::ofstream bad(badBmp, std::ios::binary);
        bad.write("NOTABMP", 7);
    }
    Expect(!rhi::Texture2D::DecodeBmpFile(badBmp, w, h, decoded), "DecodeBmpFile must reject invalid/corrupted BMP");
    Expect(!rhi::Texture2D::DecodeBmpFile(tempDir / "missing.bmp", w, h, decoded), "DecodeBmpFile must reject missing BMP");

    std::filesystem::remove_all(tempDir);

    core::Logger::Info("All AkiraRHI unit tests PASSED.");
    return 0;
}
