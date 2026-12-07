#pragma once

#include "akira/scene/Scene.hpp"
#include <string>
#include <string_view>
#include <memory>

namespace akira::scene {

class SceneSerializer {
public:
    explicit SceneSerializer(std::shared_ptr<Scene> scene);
    explicit SceneSerializer(Scene* scene);

    bool Serialize(std::string_view filePath);
    bool Deserialize(std::string_view filePath);

    [[nodiscard]] std::string SerializeToString();
    bool DeserializeFromString(std::string_view jsonString);

private:
    Scene* m_scene{nullptr};
};

} // namespace akira::scene

