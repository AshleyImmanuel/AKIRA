#pragma once

#include "akira/renderer/SpriteRenderer.hpp"
#include "akira/core/Math.hpp"
#include <vector>

namespace akira::renderer {

struct DebugBox {
    core::Vec2 center;
    core::Vec2 size;
    bool isTrigger{false};
};

class Debugger {
public:
    Debugger() = default;

    void SetShowColliders(bool show) { m_showColliders = show; }
    [[nodiscard]] bool IsShowingColliders() const { return m_showColliders; }

    void ToggleColliders() { m_showColliders = !m_showColliders; }

    // Renders wireframe boxes for colliders
    void RenderBoxes(SpriteRenderer& renderer, const std::vector<DebugBox>& boxes);

private:
    bool m_showColliders{false};
};

} // namespace akira::renderer
