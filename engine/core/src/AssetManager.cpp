#include "akira/core/AssetManager.hpp"
#include "akira/core/Log.hpp"
#include "akira/core/json.hpp"

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

#include <fstream>

using json = nlohmann::ordered_json;

namespace akira::core {

AssetManager::AssetManager(std::filesystem::path projectRoot) {
    SetProjectRoot(std::move(projectRoot));
}

bool AssetManager::SetProjectRoot(std::filesystem::path projectRoot) {
    m_projectRoot = std::move(projectRoot);
    if (!std::filesystem::exists(m_projectRoot)) {
        std::filesystem::create_directories(m_projectRoot);
    }
    LoadManifest();
    RefreshRegistry();
    SaveManifest();
    return true;
}

bool AssetManager::CreateProjectStructure() {
    if (m_projectRoot.empty()) return false;

    const std::vector<std::string> standardDirs = {
        "Assets",
        "Scenes",
        "Scripts",
        "Prefabs",
        "Audio",
        "Animations",
        "Tilemaps",
        "UI",
        "Settings",
        ".akira"
    };

    for (const auto& dir : standardDirs) {
        std::filesystem::create_directories(m_projectRoot / dir);
    }

    core::Logger::Info("Created standard AKIRA project hierarchy at: {}", m_projectRoot.string());
    return true;
}

AssetType AssetManager::DeduceAssetType(const std::filesystem::path& path) {
    auto ext = path.extension().string();
    for (char& c : ext) c = static_cast<char>(std::tolower(c));

    if (ext == ".png" || ext == ".jpg" || ext == ".jpeg" || ext == ".bmp") return AssetType::Texture;
    if (ext == ".wav" || ext == ".ogg" || ext == ".mp3" || ext == ".flac") return AssetType::Audio;
    if (ext == ".scene") return AssetType::Scene;
    if (ext == ".cs" || ext == ".hpp" || ext == ".cpp") return AssetType::Script;
    if (ext == ".tilemap") return AssetType::Tilemap;
    if (ext == ".anim") return AssetType::Animation;
    if (ext == ".prefab") return AssetType::Prefab;

    return AssetType::Unknown;
}

void AssetManager::RefreshRegistry() {
    if (m_projectRoot.empty() || !std::filesystem::exists(m_projectRoot)) return;

    // Prune entries whose backing files no longer exist on disk
    for (auto it = m_registry.begin(); it != m_registry.end(); ) {
        if (!std::filesystem::exists(m_projectRoot / it->second.relativePath)) {
            m_pathToId.erase(it->second.relativePath);
            it = m_registry.erase(it);
        } else {
            ++it;
        }
    }

    for (const auto& entry : std::filesystem::recursive_directory_iterator(m_projectRoot)) {
        if (!entry.is_regular_file()) continue;

        auto relPath = std::filesystem::relative(entry.path(), m_projectRoot).generic_string();
        if (relPath.rfind(".akira", 0) == 0) continue; // Skip internal metadata folder

        auto existing = m_pathToId.find(relPath);
        if (existing == m_pathToId.end()) {
            // New asset discovered!
            UUID newId;
            AssetMetadata meta;
            meta.id = newId;
            meta.relativePath = relPath;
            meta.type = DeduceAssetType(entry.path());
            meta.fileSizeBytes = entry.file_size();

            m_registry[newId] = meta;
            m_pathToId[relPath] = newId;
        } else {
            auto metaIt = m_registry.find(existing->second);
            if (metaIt != m_registry.end()) {
                metaIt->second.type = DeduceAssetType(entry.path());
                metaIt->second.fileSizeBytes = entry.file_size();
            }
        }
    }
}

UUID AssetManager::GetAssetID(std::string_view relativePath) const {
    auto it = m_pathToId.find(std::string(relativePath));
    return it != m_pathToId.end() ? it->second : UUID::Empty;
}

std::filesystem::path AssetManager::GetAssetPath(UUID id) const {
    auto it = m_registry.find(id);
    if (it != m_registry.end()) {
        return m_projectRoot / it->second.relativePath;
    }
    return {};
}

const AssetMetadata* AssetManager::GetMetadata(UUID id) const {
    auto it = m_registry.find(id);
    return it != m_registry.end() ? &it->second : nullptr;
}

std::vector<AssetMetadata> AssetManager::GetAssetsByType(AssetType type) const {
    std::vector<AssetMetadata> results;
    for (const auto& [id, meta] : m_registry) {
        if (meta.type == type) {
            results.push_back(meta);
        }
    }
    return results;
}

bool AssetManager::SaveManifest() {
    if (m_projectRoot.empty()) return false;

    auto manifestPath = m_projectRoot / ".akira" / "asset_manifest.json";
    std::filesystem::create_directories(manifestPath.parent_path());

    json root;
    root["version"] = "1.0.0";
    json assetsJson = json::array();

    for (const auto& [id, meta] : m_registry) {
        assetsJson.push_back({
            {"id", id.ToString()},
            {"path", meta.relativePath},
            {"type", static_cast<int>(meta.type)},
            {"size", meta.fileSizeBytes}
        });
    }

    root["assets"] = assetsJson;

    std::ofstream file(manifestPath);
    if (!file.is_open()) return false;
    file << root.dump(4);
    return true;
}

bool AssetManager::LoadManifest() {
    if (m_projectRoot.empty()) return false;

    auto manifestPath = m_projectRoot / ".akira" / "asset_manifest.json";
    if (!std::filesystem::exists(manifestPath)) return false;

    std::ifstream file(manifestPath);
    if (!file.is_open()) return false;

    try {
        json root = json::parse(file);
        if (!root.contains("assets") || !root["assets"].is_array()) return false;

        m_registry.clear();
        m_pathToId.clear();

        for (const auto& item : root["assets"]) {
            std::string idStr = item.value("id", "");
            uint64_t rawId = std::stoull(idStr, nullptr, 16);
            UUID id(rawId);

            AssetMetadata meta;
            meta.id = id;
            meta.relativePath = item.value("path", "");
            meta.type = static_cast<AssetType>(item.value("type", 0));
            meta.fileSizeBytes = item.value("size", static_cast<uint64_t>(0));

            m_registry[id] = meta;
            m_pathToId[meta.relativePath] = id;
        }

        return true;
    } catch (...) {
        return false;
    }
}

bool AssetManager::EnsureProjectRootWorkingDir() {
    auto checkDir = [](const std::filesystem::path& p) -> bool {
        return std::filesystem::exists(p / "projects/FirstSteps/Scenes/FirstSteps.scene") ||
               std::filesystem::exists(p / "projects/FirstSteps/project.akira") ||
               std::filesystem::exists(p / "MASTER_SPEC.md");
    };

    std::filesystem::path cur = std::filesystem::current_path();
    if (checkDir(cur)) {
        return true;
    }

    std::filesystem::path probe = cur;
    for (int i = 0; i < 5; ++i) {
        if (checkDir(probe)) {
            std::filesystem::current_path(probe);
            core::Logger::Info("Resolved project root working directory: {}", probe.generic_string());
            return true;
        }
        if (!probe.has_parent_path() || probe == probe.parent_path()) break;
        probe = probe.parent_path();
    }

#if defined(_WIN32)
    wchar_t exePathBuf[MAX_PATH];
    if (GetModuleFileNameW(nullptr, exePathBuf, MAX_PATH) > 0) {
        std::filesystem::path exeDir = std::filesystem::path(exePathBuf).parent_path();
        probe = exeDir;
        for (int i = 0; i < 5; ++i) {
            if (checkDir(probe)) {
                std::filesystem::current_path(probe);
                core::Logger::Info("Resolved project root working directory from executable path: {}", probe.generic_string());
                return true;
            }
            if (!probe.has_parent_path() || probe == probe.parent_path()) break;
            probe = probe.parent_path();
        }
    }
#endif

    core::Logger::Warn("Could not automatically locate project root; keeping current path: {}", cur.generic_string());
    return false;
}

} // namespace akira::core

