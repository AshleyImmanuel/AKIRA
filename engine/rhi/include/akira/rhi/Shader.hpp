#pragma once

#include "akira/rhi/OpenGL.hpp"
#include "akira/core/Math.hpp"
#include <string_view>
#include <string>

namespace akira::rhi {

class Shader {
public:
    Shader() = default;
    ~Shader();

    Shader(const Shader&) = delete;
    Shader& operator=(const Shader&) = delete;

    Shader(Shader&& other) noexcept;
    Shader& operator=(Shader&& other) noexcept;

    bool LoadFromSource(std::string_view vertexSrc, std::string_view fragmentSrc);
    void Bind() const;
    void Unbind() const;
    void Destroy();

    void SetMat4(std::string_view name, const core::Mat4& matrix);
    void SetInt(std::string_view name, int value);
    void SetFloat4(std::string_view name, float x, float y, float z, float w);
    void SetFloat2(std::string_view name, float x, float y);
    void SetColor(std::string_view name, const core::Color4& color);

    [[nodiscard]] GLuint GetRendererID() const { return m_rendererID; }
    [[nodiscard]] bool IsValid() const { return m_rendererID != 0; }

private:
    GLint GetUniformLocation(std::string_view name);
    static GLuint CompileStage(GLenum type, std::string_view source);

    GLuint m_rendererID{0};
};

} // namespace akira::rhi

