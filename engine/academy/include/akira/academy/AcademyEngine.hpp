#pragma once

#include "akira/scene/Scene.hpp"
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>
#include <unordered_map>
#include <filesystem>

namespace akira::academy {

enum class LessonStatus {
    NotStarted = 0,
    InProgress,
    Completed,
    Skipped
};

struct Concept {
    std::string id;       // e.g. "physics.collision_layers"
    std::string title;
    std::string summary;
    bool bookmarked{false};
    std::string userNote;
};

struct Lesson {
    uint32_t index{0};
    std::string id;       // e.g. "lesson_04_movement"
    std::string title;
    std::string description;
    LessonStatus status{LessonStatus::NotStarted};
    std::vector<Concept> concepts;
};

class AcademyEngine {
public:
    AcademyEngine() = default;

    bool Initialize(std::filesystem::path storageDir);

    [[nodiscard]] const std::vector<Lesson>& GetLessons() const { return m_lessons; }
    [[nodiscard]] const Lesson* GetLesson(uint32_t index) const;

    void SetLessonStatus(uint32_t index, LessonStatus status);
    void SetConceptBookmark(std::string_view conceptId, bool bookmarked);
    void SetConceptNote(std::string_view conceptId, std::string_view note);
    void ResetLearningProgress();

    [[nodiscard]] size_t GetCompletedLessonCount() const;
    [[nodiscard]] std::vector<Concept> GetBookmarkedConcepts() const;
    [[nodiscard]] std::vector<Concept> SearchConcepts(std::string_view query) const;

    // Generates the official "First Steps" platformer capstone project
    bool GenerateFirstStepsCapstone(std::filesystem::path targetDir);

    bool SaveProgress();
    bool LoadProgress();

private:
    void BuildCurriculumManifest();

    std::filesystem::path m_storageDir;
    std::vector<Lesson> m_lessons;
    std::unordered_map<std::string, Concept*> m_conceptLookup;
};

} // namespace akira::academy

