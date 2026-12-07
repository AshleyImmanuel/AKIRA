#include "akira/rhi/Shader.hpp"
#include "akira/core/Log.hpp"
#include <vector>

namespace akira::rhi {

Shader::~Shader() {
    Destroy();
}

Shader::Shader(Shader&& other) noexcept : m_rendererID(other.m_rendererID) {
    other.m_rendererID = 0;
}

Shader& Shader::operator=(Shader&& other) noexcept {
    if (this != &other) {
        Destroy();
        m_rendererID = other.m_rendererID;
        other.m_rendererID = 0;
    }
    return *this;
}

void Shader::Destroy() {
    if (m_rendererID != 0) {
        glDeleteProgram(m_rendererID);
        m_rendererID = 0;
    }
}

GLuint Shader::CompileStage(GLenum type, std::string_view source) {
    GLuint shader = glCreateShader(type);
    const GLchar* src = source.data();
    GLint len = static_cast<GLint>(source.length());
    glShaderSource(shader, 1, &src, &len);
    glCompileShader(shader);

    GLint compiled = 0;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &compiled);
    if (!compiled) {
        GLint logLen = 0;
        glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &logLen);
        std::vector<char> infoLog(logLen > 0 ? logLen : 512);
        glGetShaderInfoLog(shader, static_cast<GLsizei>(infoLog.size()), nullptr, infoLog.data());
        core::Logger::Error("Shader stage compilation failed (Type: {}):\n{}",
                            type == GL_VERTEX_SHADER ? "VERTEX" : "FRAGMENT", infoLog.data());
        glDeleteShader(shader);
        return 0;
    }
    return shader;
}

bool Shader::LoadFromSource(std::string_view vertexSrc, std::string_view fragmentSrc) {
    Destroy();

    GLuint vs = CompileStage(GL_VERTEX_SHADER, vertexSrc);
    if (!vs) return false;

    GLuint fs = CompileStage(GL_FRAGMENT_SHADER, fragmentSrc);
    if (!fs) {
        glDeleteShader(vs);
        return false;
    }

    GLuint program = glCreateProgram();
    glAttachShader(program, vs);
    glAttachShader(program, fs);
    glLinkProgram(program);

    GLint linked = 0;
    glGetProgramiv(program, GL_LINK_STATUS, &linked);
    if (!linked) {
        GLint logLen = 0;
        glGetProgramiv(program, GL_INFO_LOG_LENGTH, &logLen);
        std::vector<char> infoLog(logLen > 0 ? logLen : 512);
        glGetProgramInfoLog(program, static_cast<GLsizei>(infoLog.size()), nullptr, infoLog.data());
        core::Logger::Error("Shader program linking failed:\n{}", infoLog.data());
        glDeleteProgram(program);
        glDeleteShader(vs);
        glDeleteShader(fs);
        return false;
    }

    glDeleteShader(vs);
    glDeleteShader(fs);

    m_rendererID = program;
    core::Logger::Info("Shader program compiled and linked successfully (ID: {})", m_rendererID);
    return true;
}

void Shader::Bind() const {
    if (m_rendererID) {
        glUseProgram(m_rendererID);
    }
}

void Shader::Unbind() const {
    glUseProgram(0);
}

GLint Shader::GetUniformLocation(std::string_view name) {
    if (!m_rendererID) return -1;
    std::string nullTerminated(name);
    return glGetUniformLocation(m_rendererID, nullTerminated.c_str());
}

void Shader::SetMat4(std::string_view name, const core::Mat4& matrix) {
    GLint loc = GetUniformLocation(name);
    if (loc != -1) {
        glUniformMatrix4fv(loc, 1, GL_FALSE, matrix.Data());
    }
}

void Shader::SetInt(std::string_view name, int value) {
    GLint loc = GetUniformLocation(name);
    if (loc != -1) {
        glUniform1i(loc, value);
    }
}

void Shader::SetFloat4(std::string_view name, float x, float y, float z, float w) {
    GLint loc = GetUniformLocation(name);
    if (loc != -1) {
        glUniform4f(loc, x, y, z, w);
    }
}

void Shader::SetFloat2(std::string_view name, float x, float y) {
    GLint loc = GetUniformLocation(name);
    if (loc != -1) {
        glUniform2f(loc, x, y);
    }
}

void Shader::SetColor(std::string_view name, const core::Color4& color) {
    SetFloat4(name, color.r, color.g, color.b, color.a);
}

} // namespace akira::rhi

