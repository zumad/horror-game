// How far somebody has come, and what the notebook says about the places behind him.
// Kept in a text file between one evening and the next.
#pragma once
#include <array>
#include <filesystem>
#include <string>
#include <vector>

class Story;

// A page of the notebook that he has turned.
struct Page {
    std::string title;               // empty when there is nothing on it
    std::vector<std::string> notes;
    std::string sentence;            // what it added up to, or what is left of that
    bool told = false;               // he gave it away, and has not known it since
};

// The page of the scene he is leaving.
Page turned(const Story& story);

struct Progress {
    static constexpr int kScenes = 9;

    int scene = 0;                    // where to go on, counting from 0, which is the beginning
    bool over = false;                // he got to the end of it
    unsigned endings = 0;             // which ends have been seen, a bit for each
    std::array<Page, kScenes> pages;  // of the scenes before this one

    bool under() const { return scene > 0 && !over; }  // there is something to go on with

    // A file that is missing or damaged is no progress at all.
    static Progress load(const std::filesystem::path& path);
    // The old file stays until the new one is complete. False when it could not be written.
    bool save(const std::filesystem::path& path) const;
};
