#include "assets.h"

#include <cstdlib>
#include <fstream>
#include <iterator>
#include <stdexcept>

std::string asset(std::string_view path) {
    if (const char* root = std::getenv("WATER_ASSETS")) {
        std::ifstream f(std::string(root) + "/" + std::string(path), std::ios::binary);
        if (f) return {std::istreambuf_iterator<char>(f), {}};
    }
    int n = 0;
    const EmbeddedAsset* table = embeddedAssets(n);
    for (int i = 0; i < n; ++i)
        if (path == table[i].path) return {reinterpret_cast<const char*>(table[i].data), table[i].size};
    throw std::runtime_error("missing asset: " + std::string(path));
}
