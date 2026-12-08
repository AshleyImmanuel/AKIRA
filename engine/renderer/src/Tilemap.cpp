#include "akira/renderer/Tilemap.hpp"

#include <algorithm>

namespace akira::renderer {

Tilemap::Tilemap(uint32_t width, uint32_t height, float tileSize)
    : m_width(width), m_height(height), m_tileSize(tileSize), m_tiles(width * height) {}

void Tilemap::SetTile(uint32_t x, uint32_t y, const Tile& tile) {
    if (x < m_width && y < m_height) {
        m_tiles[y * m_width + x] = tile;
    }
}

const Tile* Tilemap::GetTile(uint32_t x, uint32_t y) const {
    if (x < m_width && y < m_height) {
        return &m_tiles[y * m_width + x];
    }
    return nullptr;
}

Tile* Tilemap::GetTile(uint32_t x, uint32_t y) {
    if (x < m_width && y < m_height) {
        return &m_tiles[y * m_width + x];
    }
    return nullptr;
}

void Tilemap::Clear() {
    std::fill(m_tiles.begin(), m_tiles.end(), Tile{});
}

void Tilemap::Render(SpriteRenderer& renderer, const core::Vec2& mapOrigin) const {
    core::Vec2 tileSize{m_tileSize, m_tileSize};

    for (uint32_t y = 0; y < m_height; ++y) {
        for (uint32_t x = 0; x < m_width; ++x) {
            const auto& tile = m_tiles[y * m_width + x];
            if (tile.id < 0) continue; // Empty tile

            core::Vec2 worldPos = mapOrigin + core::Vec2{
                static_cast<float>(x) * m_tileSize + m_tileSize * 0.5f,
                static_cast<float>(y) * m_tileSize + m_tileSize * 0.5f
            };

            core::Color4 color = core::Color4::White();
            if (tile.isHazard) {
                color = core::Color4{0.9f, 0.2f, 0.2f, 1.0f}; // Red for hazards
            } else if (tile.isCollectible) {
                color = core::Color4{0.9f, 0.8f, 0.2f, 1.0f}; // Gold for collectibles
            } else if (tile.isSolid) {
                color = core::Color4{0.25f, 0.55f, 0.35f, 1.0f}; // Green for platforms
            }

            renderer.DrawQuad(worldPos, tileSize, color);
        }
    }
}

std::vector<TileColliderDef> Tilemap::GetColliderDefs(const core::Vec2& mapOrigin) const {
    std::vector<TileColliderDef> defs;

    for (uint32_t y = 0; y < m_height; ++y) {
        for (uint32_t x = 0; x < m_width; ++x) {
            const auto& tile = m_tiles[y * m_width + x];
            if (!tile.isSolid && !tile.isHazard && !tile.isCollectible) continue;

            core::Vec2 worldPos = mapOrigin + core::Vec2{
                static_cast<float>(x) * m_tileSize + m_tileSize * 0.5f,
                static_cast<float>(y) * m_tileSize + m_tileSize * 0.5f
            };

            std::string tag = tile.isHazard ? "Hazard" : (tile.isCollectible ? "Collectible" : "Ground");
            defs.push_back({worldPos, {m_tileSize, m_tileSize}, tile.isHazard || tile.isCollectible, tag});
        }
    }
    return defs;
}

} // namespace akira::renderer
