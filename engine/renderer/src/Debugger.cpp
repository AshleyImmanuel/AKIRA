#include "akira/renderer/Debugger.hpp"

namespace akira::renderer {

void Debugger::RenderBoxes(SpriteRenderer& renderer, const std::vector<DebugBox>& boxes) {
    if (!m_showColliders) return;

    constexpr float lineWidth = 2.0f;

    for (const auto& box : boxes) {
        core::Vec2 half = box.size * 0.5f;

        core::Color4 color = box.isTrigger ? core::Color4{1.0f, 0.85f, 0.1f, 0.85f} // Yellow for triggers
                                           : core::Color4{0.1f, 0.95f, 0.2f, 0.85f}; // Green for solid

        // Top edge
        renderer.DrawQuad({box.center.x, box.center.y + half.y}, {box.size.x, lineWidth}, color);
        // Bottom edge
        renderer.DrawQuad({box.center.x, box.center.y - half.y}, {box.size.x, lineWidth}, color);
        // Left edge
        renderer.DrawQuad({box.center.x - half.x, box.center.y}, {lineWidth, box.size.y}, color);
        // Right edge
        renderer.DrawQuad({box.center.x + half.x, box.center.y}, {lineWidth, box.size.y}, color);
    }
}

} // namespace akira::renderer
