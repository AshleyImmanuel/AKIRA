#pragma once

#include "akira/rhi/OpenGL.hpp"
#include "akira/core/Math.hpp"
#include <span>
#include <vector>

namespace akira::rhi {

struct Vertex2D {
    core::Vec2 position;
    core::Vec2 texCoord;
    core::Color4 color;
};

class VertexBuffer {
public:
    VertexBuffer() = default;
    ~VertexBuffer();

    VertexBuffer(const VertexBuffer&) = delete;
    VertexBuffer& operator=(const VertexBuffer&) = delete;

    VertexBuffer(VertexBuffer&& other) noexcept;
    VertexBuffer& operator=(VertexBuffer&& other) noexcept;

    void Create(std::span<const Vertex2D> vertices, bool isDynamic = false);
    void SetData(std::span<const Vertex2D> vertices);
    void Bind() const;
    void Unbind() const;
    void Destroy();

    [[nodiscard]] GLuint GetRendererID() const { return m_rendererID; }

private:
    GLuint m_rendererID{0};
};

class IndexBuffer {
public:
    IndexBuffer() = default;
    ~IndexBuffer();

    IndexBuffer(const IndexBuffer&) = delete;
    IndexBuffer& operator=(const IndexBuffer&) = delete;

    IndexBuffer(IndexBuffer&& other) noexcept;
    IndexBuffer& operator=(IndexBuffer&& other) noexcept;

    void Create(std::span<const uint32_t> indices);
    void Bind() const;
    void Unbind() const;
    void Destroy();

    [[nodiscard]] GLuint GetRendererID() const { return m_rendererID; }
    [[nodiscard]] uint32_t GetCount() const { return m_count; }

private:
    GLuint m_rendererID{0};
    uint32_t m_count{0};
};

class VertexArray {
public:
    VertexArray() = default;
    ~VertexArray();

    VertexArray(const VertexArray&) = delete;
    VertexArray& operator=(const VertexArray&) = delete;

    VertexArray(VertexArray&& other) noexcept;
    VertexArray& operator=(VertexArray&& other) noexcept;

    void Create();
    void Bind() const;
    void Unbind() const;
    void Destroy();

    void ConfigureLayout();

    [[nodiscard]] GLuint GetRendererID() const { return m_rendererID; }

private:
    GLuint m_rendererID{0};
};

} // namespace akira::rhi

