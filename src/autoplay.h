// Plays every scene by itself, through the same input the player uses. Used as a test
// (it fails if a scene cannot be finished) and to take screenshots.
#pragma once
#include <functional>
#include <string>
#include <utility>
#include <vector>

#include "game.h"

struct AutoplayOptions {
    bool holdBack = false;     // answer every telephone with the other choice
    int holdBackAt = 0;        // or only some: 1 the well house, 2 the post office, 4 the meetinghouse, added up
    bool onward = false;       // with a scene: on from it to the end, as somebody does who picked it from the menu
    int scene = 0;             // only this one, 0 for all of them
    std::string answer = "told";  // what the well is told: told, kept or false
    std::string shots;         // folder for pictures, empty for none
    std::string only;          // names of pictures with commas between, empty for all of them
    std::vector<std::pair<glm::vec3, glm::vec3>> from;  // only pictures from these places, of what is there, and nothing is played
    float after = 9;           // that many seconds into the scene
    std::string at;            // or, when it is given, at the moment it would have taken the picture of this name
    std::string sound;         // a .wav of everything heard, empty for none

    // A player who does not do as he is told. Each of these fails the run when the game cannot be finished afterwards.
    bool impatient = false;    // presses E the moment a line may be skipped
    bool twice = false;        // the whole story, back to the title, and the whole story again
    float interrupt = 0;       // walks out of the scene after this many seconds of it, to the title; 0 for never
    unsigned monkey = 0;       // then, before he leaves: keys at random from this seed; 0 for none
    float monkeyFor = 90;      // for this many seconds
    int then = 0;              // and plays this scene to its end instead; 0 for the one he walked out of
};

// step: advances the game one frame. picture: draws the current frame to a file.
// Returns 0 when the last scene was finished.
int autoplay(Game& game, Audio& audio, const AutoplayOptions& options,
             const std::function<void(const std::string&)>& picture);
