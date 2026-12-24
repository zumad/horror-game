// Plays every scene by itself, through the same input the player uses. Used as a test
// (it fails if a scene cannot be finished) and to take screenshots.
#pragma once
#include <functional>
#include <string>

#include "game.h"

struct AutoplayOptions {
    bool holdBack = false;     // answer both telephones with the other choice
    int scene = 0;             // only this one, 0 for all of them
    std::string answer = "told";  // what the well is told: told, kept or false
    std::string shots;         // folder for pictures, empty for none
    std::string only;          // names of pictures with commas between, empty for all of them
    std::string sound;         // a .wav of everything heard, empty for none
};

// step: advances the game one frame. picture: draws the current frame to a file.
// Returns 0 when the last scene was finished.
int autoplay(Game& game, Audio& audio, const AutoplayOptions& options,
             const std::function<void(const std::string&)>& picture);
