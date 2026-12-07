#include "akira/rhi/Buffer.hpp"
#include <cstddef>

namespace akira::rhi {

// VertexBuffer
VertexBuffer::~VertexBuffer() {
    Destroy();
}

VertexBuffer::VertexBuffer(VertexBuffer&& other) noexcept : m_rendererID(other.m_rendererID) {
    other.m_rendererID = 0;
}

VertexBuffer& VertexBuffer::operator=(VertexBuffer&& other) noexcept {
    if (this != &other) {
        Destroy();
        m_rendererID = other.m_rendererID;
        other.m_rendererID = 0;
    }
    return *this;
}

void VertexBuffer::Create(std::span<const Vertex2D> vertices, bool isDynamic) {
    Destroy();
    glGenBuffers(1, &m_rendererID);
    glBindBuffer(GL_ARRAY_BUFFER, m_rendererID);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(vertices.size_bytes()),
                 vertices.data(), isDynamic ? GL_DYNAMIC_DRAW : GL_STATIC_DRAW);
}

void VertexBuffer::SetData(std::span<const Vertex2D> vertices) {
    glBindBuffer(GL_ARRAY_BUFFER, m_rendererID);
    glBufferSubData(GL_ARRAY_BUFFER, 0, static_cast<GLsizeiptr>(vertices.size_bytes()), vertices.data());
}

void VertexBuffer::Bind() const {
    glBindBuffer(GL_ARRAY_BUFFER, m_rendererID);
}

void VertexBuffer::Unbind() const {
    glBindBuffer(GL_ARRAY_BUFFER, 0);
}

void VertexBuffer::Destroy() {
    if (m_rendererID != 0) {
        glDeleteBuffers(1, &m_rendererID);
        m_rendererID = 0;
    }
}

// IndexBuffer
IndexBuffer::~IndexBuffer() {
    Destroy();
}

IndexBuffer::IndexBuffer(IndexBuffer&& other) noexcept
    : m_rendererID(other.m_rendererID), m_count(other.m_count) {
    other.m_rendererID = 0;
    other.m_count = 0;
}

IndexBuffer& IndexBuffer::operator=(IndexBuffer&& other) noexcept {
    if (this != &other) {
        Destroy();
        m_rendererID = other.m_rendererID;
        m_count = other.m_count;
        other.m_rendererID = 0;
        other.m_count = 0;
    }
    return *this;
}

void IndexBuffer::Create(std::span<const uint32_t> indices) {
    Destroy();
    m_count = static_cast<uint32_t>(indices.size());
    glGenBuffers(1, &m_rendererID);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, m_rendererID);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, static_cast<GLsizeiptr>(indices.size_bytes()),
                 indices.data(), GL_STATIC_DRAW);
}

void IndexBuffer::Bind() const {
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, m_rendererID);
}

void IndexBuffer::Unbind() const {
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
}

void IndexBuffer::Destroy() {
    if (m_rendererID != 0) {
        glDeleteBuffers(1, &m_rendererID);
        m_rendererID = 0;
        m_count = 0;
    }
}

// VertexArray
VertexArray::~VertexArray() {
    Destroy();
}

VertexArray::VertexArray(VertexArray&& other) noexcept : m_rendererID(other.m_rendererID) {
    other.m_rendererID = 0;
}

VertexArray& VertexArray::operator=(VertexArray&& other) noexcept {
    if (this != &other) {
        Destroy();
        m_rendererID = other.m_rendererID;
        other.m_rendererID = 0;
    }
    return *this;
}

void VertexArray::Create() {
    Destroy();
    glGenVertexArrays(1, &m_rendererID);
    glBindVertexArray(m_rendererID);
}

void VertexArray::Bind() const {
    glBindVertexArray(m_rendererID);
}

void VertexArray::Unbind() const {
    glBindVertexArray(0);
}

void VertexArray::Destroy() {
    if (m_rendererID != 0) {
        glDeleteVertexArrays(1, &m_rendererID);
        m_rendererID = 0;
    }
}

void VertexArray::ConfigureLayout() {
    // Attribute 0: Position (vec2, 2 floats)
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex2D),
                          reinterpret_cast<const void*>(offsetof(Vertex2D, position)));

    // Attribute 1: TexCoord (vec2, 2 floats)
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex2D),
                          reinterpret_cast<const void*>(offsetof(Vertex2D, texCoord)));

    // Attribute 2: Color (vec4, 4 floats)
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, sizeof(Vertex2D),
                          reinterpret_cast<const void*>(offsetof(Vertex2D, color)));
}

} // namespace akira::rhi

