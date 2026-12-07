#include "akira/core/UUID.hpp"
#include <random>
#include <format>

namespace akira::core {

const UUID UUID::Empty{0};

static std::random_device s_randomDevice;
static std::mt19937_64 s_engine(s_randomDevice());
static std::uniform_int_distribution<uint64_t> s_distribution;

UUID::UUID() : m_uuid(s_distribution(s_engine)) {
    // Avoid generating 0 for valid UUIDs
    while (m_uuid == 0) {
        m_uuid = s_distribution(s_engine);
    }
}

UUID::UUID(uint64_t uuid) : m_uuid(uuid) {}

std::string UUID::ToString() const {
    return std::format("{:016x}", m_uuid);
}

} // namespace akira::core

