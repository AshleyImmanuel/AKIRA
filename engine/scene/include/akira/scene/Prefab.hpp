#pragma once

#include "akira/scene/Entity.hpp"
#include "akira/scene/Scene.hpp"
#include <string>
#include <string_view>
#include <filesystem>

namespace akira::scene {

class Prefab {
public:
    static bool SavePrefab(Entity entity, const std::filesystem::path& filePath);
    static Entity Instantiate(Scene& scene, const std::filesystem::path& filePath);
    static Entity InstantiateFromString(Scene& scene, std::string_view jsonString);
};

} // namespace akira::scene

