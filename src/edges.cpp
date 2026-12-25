#include "edges.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <deque>
#include <filesystem>
#include <vector>

#include "diner_world.h"
#include "gatehouse_world.h"
#include "hale_world.h"
#include "meeting_world.h"
#include "office_world.h"
#include "school_world.h"
#include "stb_image_write.h"
#include "street_world.h"
#include "wellhouse_world.h"

using glm::vec2;
using glm::vec3;

namespace {
constexpr float kWide = 0.24f;               // as broad as he is
constexpr float kLow = 0.30f, kHigh = 1.7f;  // what is lower than this he would step over, and higher he would walk under
constexpr float kNear = 0.36f;               // how far in front of his chest the thing that stops him may be

struct Map {
    vec2 lo;
    int w, h;
    static constexpr float kCell = 0.05f;
    std::vector<unsigned char> full;

    Map(vec2 from, vec2 to) : lo(from), w(static_cast<int>((to.x - from.x) / kCell)), h(static_cast<int>((to.y - from.y) / kCell)), full(static_cast<size_t>(w) * h) {}
    int at(vec2 p) const {
        const int x = static_cast<int>(std::floor((p.x - lo.x) / kCell)), y = static_cast<int>(std::floor((p.y - lo.y) / kCell));
        return x < 0 || y < 0 || x >= w || y >= h ? -1 : y * w + x;
    }
    // Every spot where one of these triangles stands in his way.
    void lay(const Mesh& m, const Place& place) {
        for (size_t k = 0; k < m.i.size(); k += 3) {
            const vec3 a = m.v[m.i[k]].p, b = m.v[m.i[k + 1]].p, c = m.v[m.i[k + 2]].p;
            const vec3 least = glm::min(a, glm::min(b, c)), most = glm::max(a, glm::max(b, c));
            if (at({least.x, least.z}) < 0 && at({most.x, most.z}) < 0) continue;
            const float ground = place.groundAt({(a.x + b.x + c.x) / 3, (a.z + b.z + c.z) / 3});
            if (most.y < ground + kLow || least.y > ground + kHigh) continue;
            const float longest = std::max(glm::distance(a, b), std::max(glm::distance(b, c), glm::distance(c, a)));
            const int n = std::max(1, static_cast<int>(std::ceil(longest / (0.7f * kCell))));
            for (int i = 0; i <= n; ++i)
                for (int j = 0; j <= n - i; ++j) {
                    const vec3 p = a + (b - a) * (static_cast<float>(i) / n) + (c - a) * (static_cast<float>(j) / n);
                    const float up = p.y - ground;
                    if (const int cell = at({p.x, p.z}); cell >= 0 && up > kLow && up < kHigh) full[static_cast<size_t>(cell)] = 1;
                }
        }
    }
    bool thingAhead(vec2 p, vec2 dir) const {
        const float reach = kWide + kNear;
        for (float x = -reach; x <= reach; x += 0.6f * kCell)
            for (float y = -reach; y <= reach; y += 0.6f * kCell) {
                const vec2 d(x, y);
                if (glm::length(d) > reach || glm::dot(d, dir) < 0.3f * glm::length(d)) continue;
                if (const int cell = at(p + d); cell >= 0 && full[static_cast<size_t>(cell)]) return true;
            }
        return false;
    }
};

int walkAll(const Place& place, const char* name, vec2 lo, vec2 hi, const std::string& folder) {
    Map map(lo, hi);
    map.lay(place.solid, place);
    constexpr float kStep = 0.2f;
    const int w = static_cast<int>((hi.x - lo.x) / kStep), h = static_cast<int>((hi.y - lo.y) / kStep);
    std::vector<unsigned char> seen(static_cast<size_t>(w) * h);
    std::vector<vec2> refused;
    std::deque<vec2> todo{{place.start.x, place.start.z}};
    const auto cell = [&](vec2 p) {
        const int x = static_cast<int>((p.x - lo.x) / kStep), y = static_cast<int>((p.y - lo.y) / kStep);
        return p.x < lo.x || p.y < lo.y || x >= w || y >= h ? -1 : y * w + x;
    };
    seen[static_cast<size_t>(cell(todo.front()))] = 1;
    int steps = 0;
    while (!todo.empty()) {
        const vec2 p = todo.front();
        todo.pop_front();
        for (int k = 0; k < 8; ++k) {
            const float a = 0.785398f * static_cast<float>(k);
            const vec2 dir(std::cos(a), std::sin(a));
            vec2 q = p;
            for (int s = 0; s < 5; ++s) q = place.walk(q, q + dir * (kStep / 5), kWide);
            ++steps;
            // Half a meter that way: does he get there, and if he does not, what is he looking at?
            vec2 end = q;
            for (int s = 0; s < 6; ++s) end = place.walk(end, end + dir * 0.05f, kWide);
            if (glm::distance(end, p) < 0.30f && !map.thingAhead(end, dir)) refused.push_back(end + dir * (kWide + 0.1f));
            const int c = cell(q);
            if (c >= 0 && !seen[static_cast<size_t>(c)]) seen[static_cast<size_t>(c)] = 1, todo.push_back(q);
        }
    }
    std::printf("%-14s %6d steps, %4zu stopped by nothing\n", name, steps, refused.size());
    // Said in stretches of two meters, so that somebody can go and look.
    std::vector<std::pair<vec2, int>> spots;
    for (vec2 r : refused) {
        const auto at = std::find_if(spots.begin(), spots.end(), [&](const auto& s) { return glm::distance(s.first / static_cast<float>(s.second), r) < 2; });
        if (at == spots.end()) spots.push_back({r, 1});
        else at->first += r, ++at->second;
    }
    for (const auto& [sum, n] : spots)
        if (n > 1) std::printf("    %3d near x %.1f, z %.1f\n", n, sum.x / static_cast<float>(n), sum.y / static_cast<float>(n));
    if (!folder.empty()) {
        std::vector<unsigned char> rgb(static_cast<size_t>(map.w) * map.h * 3);
        const auto dot = [&](vec2 p, vec3 color, float r) {
            for (float x = -r; x <= r; x += Map::kCell)
                for (float y = -r; y <= r; y += Map::kCell)
                    if (const int c = map.at(p + vec2(x, y)); c >= 0)
                        for (int k = 0; k < 3; ++k) rgb[static_cast<size_t>(c) * 3 + static_cast<size_t>(k)] = static_cast<unsigned char>(color[k]);
        };
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x)
                if (seen[static_cast<size_t>(y) * w + x]) dot(lo + (vec2(x, y) + 0.5f) * kStep, {40, 80, 60}, kStep / 2);
        for (size_t c = 0; c < map.full.size(); ++c)
            if (map.full[c]) rgb[c * 3] = rgb[c * 3 + 1] = rgb[c * 3 + 2] = 190;
        for (vec2 r : refused) dot(r, {255, 40, 30}, 0.08f);
        for (const Thing& t : place.things) dot({t.at.x, t.at.z}, {70, 140, 255}, 0.08f);
        stbi_flip_vertically_on_write(0);
        stbi_write_png((folder + "/" + name + ".png").c_str(), map.w, map.h, 3, rgb.data(), map.w * 3);
    }
    return static_cast<int>(refused.size());
}
}  // namespace

int edges(const std::string& folder, const std::string& only) {
    if (!folder.empty()) std::filesystem::create_directories(folder);
    int all = 0;
    const auto want = [&](const char* name) { return only.empty() || only == name; };
    if (want("office")) { OfficePlace p; p.build(); all += walkAll(p, "office", {-5, -5}, {5, 5}, folder); }
    if (want("diner")) { DinerPlace p; p.build(); p.open = true; all += walkAll(p, "diner", {-13, -6}, {13, 20}, folder); }
    if (want("gatehouse")) { GatehousePlace p; p.build(); p.frontOpen = p.stairOpen = true; all += walkAll(p, "gatehouse", {-9, -11}, {12, 14}, folder); }
    if (want("wellhouse")) { World p; p.build(); all += walkAll(p, "wellhouse", {-14, -33}, {14, 46}, folder); }
    if (want("street")) { StreetPlace p; p.build(); all += walkAll(p, "street", {-13, -41}, {13, 34}, folder); }
    if (want("school")) { SchoolPlace p(false); p.build(); p.open = true; all += walkAll(p, "school", {-12, -23}, {12, 20}, folder); }
    if (want("meetinghouse")) { MeetingPlace p(false); p.build(); all += walkAll(p, "meetinghouse", {-12, -40}, {13, 26}, folder); }
    if (want("lesson")) { SchoolPlace p(true); p.build(); all += walkAll(p, "lesson", {-12, -23}, {12, 20}, folder); }
    if (want("service")) { MeetingPlace p(true); p.build(); all += walkAll(p, "service", {-12, -40}, {13, 26}, folder); }
    if (want("hale")) { HalePlace p; p.build(); all += walkAll(p, "hale", {-6, -6}, {6, 6}, folder); }
    return all;
}
