// Plays the whole scene by itself, through the same input the player uses. Used as a test
// (it fails if the scene cannot be finished) and to take screenshots.
#pragma once
#include <functional>
#include <string>

#include "game.h"

struct AutoplayOptions {
    bool holdBack = false;     // answer the telephone with the other choice
    std::string shots;         // folder for pictures, empty for none
    std::string sound;         // a .wav of everything heard, empty for none
};

// step: advances the game one frame. picture: draws the current frame to a file.
// Returns 0 when the scene was finished.
int autoplay(Game& game, World& world, Audio& audio, const AutoplayOptions& options,
             const std::function<void(const std::string&)>& picture);
