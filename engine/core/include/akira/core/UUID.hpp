#pragma once

#include <cstdint>
#include <string>
#include <functional>

namespace akira::core {

class UUID {
public:
    UUID();
    explicit UUID(uint64_t uuid);
    UUID(const UUID&) = default;
    UUID& operator=(const UUID&) = default;

    [[nodiscard]] uint64_t Value() const { return m_uuid; }
    [[nodiscard]] std::string ToString() const;

    operator uint64_t() const { return m_uuid; }
    bool operator==(const UUID& other) const { return m_uuid == other.m_uuid; }
    bool operator!=(const UUID& other) const { return m_uuid != other.m_uuid; }
    bool operator<(const UUID& other) const { return m_uuid < other.m_uuid; }

    static const UUID Empty;

private:
    uint64_t m_uuid{0};
};

} // namespace akira::core

namespace std {
template <>
struct hash<akira::core::UUID> {
    std::size_t operator()(const akira::core::UUID& uuid) const noexcept {
        return std::hash<uint64_t>()(uuid.Value());
    }
};
} // namespace std

