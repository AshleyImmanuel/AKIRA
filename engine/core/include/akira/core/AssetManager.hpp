#pragma once

#include "akira/core/UUID.hpp"
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>
#include <filesystem>

namespace akira::core {

enum class AssetType {
    Unknown = 0,
    Texture,
    Audio,
    Scene,
    Script,
    Tilemap,
    Animation,
    Prefab
};

struct AssetMetadata {
    UUID id;
    std::string relativePath;
    AssetType type{AssetType::Unknown};
    uint64_t fileSizeBytes{0};
};

class AssetManager {
public:
    AssetManager() = default;
    explicit AssetManager(std::filesystem::path projectRoot);

    bool SetProjectRoot(std::filesystem::path projectRoot);
    [[nodiscard]] const std::filesystem::path& GetProjectRoot() const { return m_projectRoot; }

    bool CreateProjectStructure();
    void RefreshRegistry();

    [[nodiscard]] UUID GetAssetID(std::string_view relativePath) const;
    [[nodiscard]] std::filesystem::path GetAssetPath(UUID id) const;
    [[nodiscard]] const AssetMetadata* GetMetadata(UUID id) const;

    [[nodiscard]] std::vector<AssetMetadata> GetAssetsByType(AssetType type) const;
    [[nodiscard]] size_t GetAssetCount() const { return m_registry.size(); }

    bool SaveManifest();
    bool LoadManifest();

    static AssetType DeduceAssetType(const std::filesystem::path& path);
    static bool EnsureProjectRootWorkingDir();

private:
    std::filesystem::path m_projectRoot;
    std::unordered_map<UUID, AssetMetadata> m_registry;
    std::unordered_map<std::string, UUID> m_pathToId;
};

} // namespace akira::core

