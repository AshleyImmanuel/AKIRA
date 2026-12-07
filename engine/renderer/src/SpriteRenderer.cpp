#include "akira/renderer/SpriteRenderer.hpp"
#include "akira/core/Log.hpp"
#include <array>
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

    // Centered unit quad (-0.5 to 0.5)
    std::array<rhi::Vertex2D, 4> vertices = {
        rhi::Vertex2D{{-0.5f, -0.5f}, {0.0f, 0.0f}, core::Color4::White()},
        rhi::Vertex2D{{ 0.5f, -0.5f}, {1.0f, 0.0f}, core::Color4::White()},
        rhi::Vertex2D{{ 0.5f,  0.5f}, {1.0f, 1.0f}, core::Color4::White()},
        rhi::Vertex2D{{-0.5f,  0.5f}, {0.0f, 1.0f}, core::Color4::White()}
    };

    std::array<uint32_t, 6> indices = {
        0, 1, 2,
        2, 3, 0
    };

    m_quadVAO.Create();
    m_quadVAO.Bind();

    m_quadVBO.Create(vertices, false);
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

    m_initialized = true;
    core::Logger::Info("SpriteRenderer initialized successfully");
    return true;
}

void SpriteRenderer::Shutdown() {
    if (m_initialized) {
        m_quadVAO.Destroy();
        m_quadVBO.Destroy();
        m_quadEBO.Destroy();
        m_whiteTexture.Destroy();
        m_shader.Destroy();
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
    m_currentProjection = projection;
    m_shader.Bind();
    m_shader.SetMat4("uProjection", m_currentProjection);
    m_shader.SetInt("uTexture", 0);
    m_quadVAO.Bind();
}

void SpriteRenderer::DrawSprite(const core::Vec2& position, const core::Vec2& size,
                                const rhi::Texture2D& texture, const core::Color4& tint) {
    core::Mat4 model = core::Mat4::Translation(position.x, position.y) * core::Mat4::Scale(size.x, size.y);
    m_shader.SetMat4("uModel", model);
    m_shader.SetColor("uTint", tint);

    texture.Bind(0);
    rhi::glDrawElements(rhi::GL_TRIANGLES, 6, rhi::GL_UNSIGNED_INT, nullptr);
}

void SpriteRenderer::DrawQuad(const core::Vec2& position, const core::Vec2& size,
                              const core::Color4& color) {
    DrawSprite(position, size, m_whiteTexture, color);
}

void SpriteRenderer::End() {
    m_quadVAO.Unbind();
    m_shader.Unbind();
}

} // namespace akira::renderer

