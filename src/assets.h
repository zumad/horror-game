#pragma once
#include <string>
#include <string_view>

struct EmbeddedAsset {
    const char* path;
    const unsigned char* data;
    unsigned size;
};
const EmbeddedAsset* embeddedAssets(int& count);

// Reads from the executable. Set WATER_ASSETS to the repository folder to read from disk instead.
std::string asset(std::string_view path);
std::string assetOr(std::string_view path, std::string missing);  // for the ones that may not be there
