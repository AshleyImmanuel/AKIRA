#pragma once

#include "akira/rhi/OpenGL.hpp"
#include "akira/rhi/Shader.hpp"
#include "akira/rhi/Texture.hpp"
#include "akira/rhi/Buffer.hpp"
#include "akira/core/Math.hpp"
#include <cstdint>
#include <vector>

namespace akira::renderer {

class SpriteRenderer {
public:
    static constexpr uint32_t kMaxQuads = 2048;

    SpriteRenderer() = default;
    ~SpriteRenderer();

    SpriteRenderer(const SpriteRenderer&) = delete;
    SpriteRenderer& operator=(const SpriteRenderer&) = delete;

    bool Initialize();
    void Shutdown();

    void SetViewport(uint32_t width, uint32_t height);
    void SetViewport(uint32_t x, uint32_t y, uint32_t width, uint32_t height);
    void SetScissor(uint32_t x, uint32_t y, uint32_t width, uint32_t height);
    void DisableScissor();
    void Clear(const core::Color4& color = core::Color4::AkiraDark());

    void Begin(const core::Mat4& projection);
    void DrawSprite(const core::Vec2& position, const core::Vec2& size,
                    const rhi::Texture2D& texture, const core::Color4& tint = core::Color4::White(),
                    float rotationDegrees = 0.0f);
    void DrawSpriteRegion(const core::Vec2& position, const core::Vec2& size,
                          const core::Vec2& uvMin, const core::Vec2& uvMax,
                          const rhi::Texture2D& texture,
                          const core::Color4& tint = core::Color4::White(),
                          float rotationDegrees = 0.0f);
    void DrawQuad(const core::Vec2& position, const core::Vec2& size,
                  const core::Color4& color, float rotationDegrees = 0.0f);
    void Flush();
    void End();

    [[nodiscard]] uint32_t GetDrawCallCount() const { return m_drawCallCount; }
    void ResetStats() { m_drawCallCount = 0; }

private:
    rhi::Shader m_shader;
    rhi::VertexArray m_quadVAO;
    rhi::VertexBuffer m_quadVBO;
    rhi::IndexBuffer m_quadEBO;
    rhi::Texture2D m_whiteTexture;
    std::vector<rhi::Vertex2D> m_vertices;
    core::Mat4 m_currentProjection{core::Mat4::Identity()};
    rhi::GLuint m_currentTextureID{0};
    uint32_t m_quadCount{0};
    uint32_t m_drawCallCount{0};
    bool m_initialized{false};
};

} // namespace akira::renderer

