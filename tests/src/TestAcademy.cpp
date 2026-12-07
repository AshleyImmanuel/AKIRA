#include "akira/academy/AcademyEngine.hpp"
#include "akira/core/Log.hpp"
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

    // Generate Capstone Project
    std::filesystem::path capstoneDir = testDir / "CapstoneGame";
    bool capOk = academy.GenerateFirstStepsCapstone(capstoneDir);
    Expect(capOk, "Capstone generation should succeed");
    Expect(std::filesystem::exists(capstoneDir / "Scenes" / "FirstSteps.scene"), "FirstSteps.scene should exist");

    // Clean up temporary test files
    std::filesystem::remove_all(testDir);

    core::Logger::Info("All AkiraAcademy unit tests PASSED.");
    return 0;
}

