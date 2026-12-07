#include "akira/renderer/SpriteRenderer.hpp"
#include "akira/core/Log.hpp"
#include <cmath>
#include <span>
#include <vector>

namespace akira::renderer {

static constexpr std::string_view s_vertexShaderSrc = R"(
#version 330 core
layout (location = 0) in vec2 aPos;
layout (location = 1) in vec2 aTexCoord;
layout (location = 2) in vec4 aColor;

uniform mat4 uProjection;
uniform mat4 uModel;

out vec2 vTexCoord;
out vec4 vColor;

void main() {
    gl_Position = uProjection * uModel * vec4(aPos, 0.0, 1.0);
    vTexCoord = aTexCoord;
    vColor = aColor;
}
)";

static constexpr std::string_view s_fragmentShaderSrc = R"(
#version 330 core
in vec2 vTexCoord;
in vec4 vColor;

uniform sampler2D uTexture;
uniform vec4 uTint;

out vec4 FragColor;

void main() {
    vec4 texColor = texture(uTexture, vTexCoord);
    FragColor = texColor * vColor * uTint;
}
)";

SpriteRenderer::~SpriteRenderer() {
    Shutdown();
}

bool SpriteRenderer::Initialize() {
    if (m_initialized) return true;

    if (!m_shader.LoadFromSource(s_vertexShaderSrc, s_fragmentShaderSrc)) {
        core::Logger::Error("Failed to compile default 2D Sprite shader");
        return false;
    }

    m_vertices.assign(static_cast<size_t>(kMaxQuads) * 4, rhi::Vertex2D{});

    std::vector<uint32_t> indices(static_cast<size_t>(kMaxQuads) * 6);
    for (uint32_t i = 0; i < kMaxQuads; ++i) {
        const uint32_t baseVertex = i * 4;
        const uint32_t baseIndex = i * 6;
        indices[baseIndex + 0] = baseVertex + 0;
        indices[baseIndex + 1] = baseVertex + 1;
        indices[baseIndex + 2] = baseVertex + 2;
        indices[baseIndex + 3] = baseVertex + 2;
        indices[baseIndex + 4] = baseVertex + 3;
        indices[baseIndex + 5] = baseVertex + 0;
    }

    m_quadVAO.Create();
    m_quadVAO.Bind();

    m_quadVBO.Create(m_vertices, true);
    m_quadVBO.Bind();

    m_quadEBO.Create(indices);
    m_quadEBO.Bind();

    m_quadVAO.ConfigureLayout();

    m_quadVAO.Unbind();
    m_quadVBO.Unbind();
    m_quadEBO.Unbind();

    // 1x1 pure white texture for drawing solid color quads
    uint8_t whitePixel[4] = {255, 255, 255, 255};
    m_whiteTexture.LoadFromMemory(1, 1, whitePixel, rhi::TextureFilter::Nearest);

    // Alpha blending setup
    rhi::glEnable(rhi::GL_BLEND);
    rhi::glBlendFunc(rhi::GL_SRC_ALPHA, rhi::GL_ONE_MINUS_SRC_ALPHA);

    m_currentTextureID = 0;
    m_quadCount = 0;
    m_drawCallCount = 0;
    m_initialized = true;
    core::Logger::Info("SpriteRenderer initialized successfully (dynamic batch capacity: {} quads)", kMaxQuads);
    return true;
}

void SpriteRenderer::Shutdown() {
    if (m_initialized) {
        m_quadVAO.Destroy();
        m_quadVBO.Destroy();
        m_quadEBO.Destroy();
        m_whiteTexture.Destroy();
        m_shader.Destroy();
        m_vertices.clear();
        m_vertices.shrink_to_fit();
        m_currentTextureID = 0;
        m_quadCount = 0;
        m_drawCallCount = 0;
        m_initialized = false;
        core::Logger::Info("SpriteRenderer shut down cleanly");
    }
}

void SpriteRenderer::SetViewport(uint32_t width, uint32_t height) {
    rhi::glViewport(0, 0, static_cast<rhi::GLsizei>(width), static_cast<rhi::GLsizei>(height));
}

void SpriteRenderer::SetViewport(uint32_t x, uint32_t y, uint32_t width, uint32_t height) {
    rhi::glViewport(static_cast<rhi::GLint>(x), static_cast<rhi::GLint>(y),
                    static_cast<rhi::GLsizei>(width), static_cast<rhi::GLsizei>(height));
}

void SpriteRenderer::SetScissor(uint32_t x, uint32_t y, uint32_t width, uint32_t height) {
    rhi::glEnable(rhi::GL_SCISSOR_TEST);
    rhi::glScissor(static_cast<rhi::GLint>(x), static_cast<rhi::GLint>(y),
                   static_cast<rhi::GLsizei>(width), static_cast<rhi::GLsizei>(height));
}

void SpriteRenderer::DisableScissor() {
    rhi::glDisable(rhi::GL_SCISSOR_TEST);
}

void SpriteRenderer::Clear(const core::Color4& color) {
    rhi::glClearColor(color.r, color.g, color.b, color.a);
    rhi::glClear(rhi::GL_COLOR_BUFFER_BIT | rhi::GL_DEPTH_BUFFER_BIT);
}

void SpriteRenderer::Begin(const core::Mat4& projection) {
    if (!m_initialized) return;

    m_currentProjection = projection;
    m_quadCount = 0;
    m_currentTextureID = 0;

    m_shader.Bind();
    m_shader.SetMat4("uProjection", m_currentProjection);
    m_shader.SetMat4("uModel", core::Mat4::Identity());
    m_shader.SetInt("uTexture", 0);
    m_shader.SetColor("uTint", core::Color4::White());
    m_quadVAO.Bind();
}

void SpriteRenderer::DrawSprite(const core::Vec2& position, const core::Vec2& size,
                                const rhi::Texture2D& texture, const core::Color4& tint,
                                float rotationDegrees) {
    DrawSpriteRegion(position, size, {0.0f, 0.0f}, {1.0f, 1.0f}, texture, tint, rotationDegrees);
}

void SpriteRenderer::DrawSpriteRegion(const core::Vec2& position, const core::Vec2& size,
                                      const core::Vec2& uvMin, const core::Vec2& uvMax,
                                      const rhi::Texture2D& texture, const core::Color4& tint,
                                      float rotationDegrees) {
    if (!m_initialized) return;

    const rhi::GLuint textureID = texture.GetRendererID();
    if (m_quadCount >= kMaxQuads || (m_quadCount > 0 && textureID != m_currentTextureID)) {
        Flush();
    }

    if (m_quadCount == 0) {
        m_currentTextureID = textureID;
    }

    const float hw = size.x * 0.5f;
    const float hh = size.y * 0.5f;
    const size_t base = static_cast<size_t>(m_quadCount) * 4;

    if (rotationDegrees != 0.0f) {
        constexpr float degToRad = 3.14159265358979323846f / 180.0f;
        const float rad = rotationDegrees * degToRad;
        const float c = std::cos(rad);
        const float s = std::sin(rad);

        const float hwc = hw * c;
        const float hws = hw * s;
        const float hhc = hh * c;
        const float hhs = hh * s;

        m_vertices[base + 0] = {{position.x - hwc + hhs, position.y - hws - hhc}, {uvMin.x, uvMin.y}, tint};
        m_vertices[base + 1] = {{position.x + hwc + hhs, position.y + hws - hhc}, {uvMax.x, uvMin.y}, tint};
        m_vertices[base + 2] = {{position.x + hwc - hhs, position.y + hws + hhc}, {uvMax.x, uvMax.y}, tint};
        m_vertices[base + 3] = {{position.x - hwc - hhs, position.y - hws + hhc}, {uvMin.x, uvMax.y}, tint};
    } else {
        m_vertices[base + 0] = {{position.x - hw, position.y - hh}, {uvMin.x, uvMin.y}, tint};
        m_vertices[base + 1] = {{position.x + hw, position.y - hh}, {uvMax.x, uvMin.y}, tint};
        m_vertices[base + 2] = {{position.x + hw, position.y + hh}, {uvMax.x, uvMax.y}, tint};
        m_vertices[base + 3] = {{position.x - hw, position.y + hh}, {uvMin.x, uvMax.y}, tint};
    }

    ++m_quadCount;
}

void SpriteRenderer::DrawQuad(const core::Vec2& position, const core::Vec2& size,
                              const core::Color4& color, float rotationDegrees) {
    DrawSpriteRegion(position, size, {0.0f, 0.0f}, {1.0f, 1.0f}, m_whiteTexture, color, rotationDegrees);
}

void SpriteRenderer::Flush() {
    if (!m_initialized || m_quadCount == 0) {
        return;
    }

    m_quadVBO.SetData(std::span<const rhi::Vertex2D>(m_vertices.data(), static_cast<size_t>(m_quadCount) * 4));

    rhi::glActiveTexture(rhi::GL_TEXTURE0);
    rhi::glBindTexture(rhi::GL_TEXTURE_2D, m_currentTextureID);

    rhi::glDrawElements(rhi::GL_TRIANGLES, static_cast<rhi::GLsizei>(m_quadCount * 6),
                        rhi::GL_UNSIGNED_INT, nullptr);

    ++m_drawCallCount;
    m_quadCount = 0;
    m_currentTextureID = 0;
}

void SpriteRenderer::End() {
    if (!m_initialized) return;

    Flush();
    m_quadVAO.Unbind();
    m_shader.Unbind();
}

} // namespace akira::renderer

