#include "akira/scene/Entity.hpp"
#include "akira/scene/Scene.hpp"

namespace akira::scene {

Entity::Entity(core::UUID id, Scene* scene)
    : m_id(id), m_scene(scene) {}

} // namespace akira::scene

