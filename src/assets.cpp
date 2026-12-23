#include "assets.h"

#include <cstdlib>
#include <fstream>
#include <iterator>
#include <stdexcept>

namespace {
bool find(std::string_view path, std::string& out) {
    if (const char* root = std::getenv("WATER_ASSETS")) {
        std::ifstream f(std::string(root) + "/" + std::string(path), std::ios::binary);
        if (f) return out.assign(std::istreambuf_iterator<char>(f), {}), true;
    }
    int n = 0;
    const EmbeddedAsset* table = embeddedAssets(n);
    for (int i = 0; i < n; ++i)
        if (path == table[i].path) return out.assign(reinterpret_cast<const char*>(table[i].data), table[i].size), true;
    return false;
}
}  // namespace

std::string asset(std::string_view path) {
    std::string out;
    if (!find(path, out)) throw std::runtime_error("missing asset: " + std::string(path));
    return out;
}
std::string assetOr(std::string_view path, std::string missing) {
    find(path, missing);
    return missing;
}
