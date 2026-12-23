#include "told.h"

#include "figure.h"

using glm::vec3;
using glm::vec4;

Told told(const std::string& who) {
    const Figure f = Figure::load("told-" + who);
    Told t;
    t.mesh.v.reserve(f.v.size());
    for (const Figure::Point& p : f.v) {
        const vec3 dye = vec3(p.tint[0], p.tint[1], p.tint[2]) / 255.0f;
        t.mesh.v.push_back({p.p, glm::normalize(vec3(p.n[0], p.n[1], p.n[2])), vec4(dye * dye, p.tint[3] / 255.0f), static_cast<float>(p.material)});
    }
    t.mesh.i = f.i;
    if (const auto at = f.spots.find("ring"); at != f.spots.end()) t.ring = at->second, t.finger = f.spots.at("ringaxis");
    return t;
}
