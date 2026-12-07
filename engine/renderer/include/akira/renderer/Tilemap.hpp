#pragma once

#include "akira/core/Math.hpp"
#include "akira/renderer/SpriteRenderer.hpp"
#include <vector>
#include <cstdint>
#include <string>

namespace akira::renderer {

struct Tile {
    int32_t id{-1}; // -1 = empty
    bool isSolid{false};
    bool isHazard{false};
    bool isCollectible{false};
};

struct TileColliderDef {
    core::Vec2 position;
    core::Vec2 size;
    bool isTrigger{false};
    std::string tag;
};

class Tilemap {
public:
    Tilemap(uint32_t width, uint32_t height, float tileSize = 32.0f);

    void SetTile(uint32_t x, uint32_t y, const Tile& tile);
    [[nodiscard]] const Tile* GetTile(uint32_t x, uint32_t y) const;
    [[nodiscard]] Tile* GetTile(uint32_t x, uint32_t y);

    [[nodiscard]] uint32_t GetWidth() const { return m_width; }
    [[nodiscard]] uint32_t GetHeight() const { return m_height; }
    [[nodiscard]] float GetTileSize() const { return m_tileSize; }

    void Clear();

    // Renders tile grid using instanced/batched quad drawing
    void Render(SpriteRenderer& renderer, const core::Vec2& mapOrigin) const;

    // Generates collider definitions for solid, hazard, and collectible tiles
    [[nodiscard]] std::vector<TileColliderDef> GetColliderDefs(const core::Vec2& mapOrigin) const;

private:
    uint32_t m_width{0};
    uint32_t m_height{0};
    float m_tileSize{32.0f};
    std::vector<Tile> m_tiles;
};

} // namespace akira::renderer
