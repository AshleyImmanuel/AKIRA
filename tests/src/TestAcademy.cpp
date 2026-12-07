#include "akira/academy/AcademyEngine.hpp"
#include "akira/core/Log.hpp"
#include "akira/core/json.hpp"
#include <fstream>
#include <iostream>
#include <cstdlib>

using namespace akira;

static void Expect(bool condition, const char* msg) {
    if (!condition) {
        core::Logger::Error("Academy Test Assertion Failed: {}", msg);
        std::exit(1);
    }
}

int main() {
    core::Logger::Info("Running AkiraAcademy Unit Tests...");

    std::filesystem::path testDir = "tests_academy_temp";
    std::filesystem::create_directories(testDir);

    academy::AcademyEngine academy;
    bool ok = academy.Initialize(testDir);
    Expect(ok, "Academy initialization should succeed");
    Expect(academy.GetLessons().size() == 9, "Curriculum should contain exactly 9 lessons");

    // Verify Lesson 4 (Player Movement)
    const auto* l4 = academy.GetLesson(4);
    Expect(l4 != nullptr, "Lesson 4 must exist");
    Expect(l4->title == "Make the Player Move", "Lesson 4 title mismatch");

    // Bookmark a concept
    academy.SetConceptBookmark("scripting.input_actions", true);
    academy.SetConceptNote("scripting.input_actions", "Remember to map WASD and Arrow keys.");

    auto bookmarks = academy.GetBookmarkedConcepts();
    Expect(bookmarks.size() == 1, "There should be exactly 1 bookmarked concept");
    Expect(bookmarks[0].id == "scripting.input_actions", "Bookmarked concept ID mismatch");
    Expect(bookmarks[0].userNote == "Remember to map WASD and Arrow keys.", "User note mismatch");

    auto searchTitleHits = academy.SearchConcepts("WASD");
    Expect(!searchTitleHits.empty(), "SearchConcepts should match summary/note text");
    auto searchNoteHits = academy.SearchConcepts("Arrow keys");
    Expect(!searchNoteHits.empty(), "SearchConcepts should match user notes");

    // Verify Lesson progress tracking & reset
    Expect(academy.GetCompletedLessonCount() == 0, "Initially zero lessons should be completed");
    academy.SetLessonStatus(0, academy::LessonStatus::Completed);
    academy.SetLessonStatus(1, academy::LessonStatus::InProgress);
    academy.SetLessonStatus(4, academy::LessonStatus::Completed);
    Expect(academy.GetCompletedLessonCount() == 2, "Completed lesson count should equal 2");

    // Generate Capstone Project
    std::filesystem::path capstoneDir = testDir / "CapstoneGame";
    bool capOk = academy.GenerateFirstStepsCapstone(capstoneDir);
    Expect(capOk, "Capstone generation should succeed");
    Expect(std::filesystem::exists(capstoneDir / "Scenes" / "FirstSteps.scene"), "FirstSteps.scene should exist");
    Expect(std::filesystem::exists(capstoneDir / "project.akira"), "project.akira should exist");
    Expect(std::filesystem::exists(capstoneDir / "Scripts" / "PlayerController.hpp"),
           "Scripts/PlayerController.hpp should exist");

    {
        std::ifstream projStream(capstoneDir / "project.akira");
        Expect(projStream.is_open(), "project.akira should be readable");
        nlohmann::ordered_json projJson = nlohmann::ordered_json::parse(projStream);
        Expect(projJson.value("name", "") == "FirstSteps", "project.akira name mismatch");
        Expect(projJson.value("start_scene", "") == "Scenes/FirstSteps.scene",
               "project.akira start_scene mismatch");
    }

    // Reset learning progress and verify both memory and persisted state
    academy.ResetLearningProgress();
    Expect(academy.GetCompletedLessonCount() == 0, "Completed lesson count should be 0 after reset");
    Expect(academy.GetBookmarkedConcepts().empty(), "Bookmarked concepts should be cleared after reset");
    for (const auto& lesson : academy.GetLessons()) {
        Expect(lesson.status == academy::LessonStatus::NotStarted,
               "All lessons should be NotStarted after reset");
        for (const auto& cpt : lesson.concepts) {
            Expect(!cpt.bookmarked, "All concept bookmarks should be cleared after reset");
            Expect(cpt.userNote.empty(), "All concept notes should be cleared after reset");
        }
    }

    academy::AcademyEngine reloaded;
    Expect(reloaded.Initialize(testDir), "Reloaded academy initialization should succeed");
    Expect(reloaded.GetCompletedLessonCount() == 0, "Persisted completed count should be 0 after reset");
    Expect(reloaded.GetBookmarkedConcepts().empty(), "Persisted bookmarks should be empty after reset");

    // Clean up temporary test files
    std::filesystem::remove_all(testDir);

    core::Logger::Info("All AkiraAcademy unit tests PASSED.");
    return 0;
}

