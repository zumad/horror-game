// What ends the ground he can walk on. Wherever he is stopped out of doors he is stopped by one of
// these: it stands in the picture, and the same call keeps him on his side of it.
#pragma once
#include <vector>

#include "place.h"

class Barriers {
public:
    using Way = std::vector<glm::vec2>;

    Barriers(Place& place, uint32_t seed) : place_(place), rng_(seed) {}

    void wall(const Way& way, float high, bool wired = false);                 // dry stone; wired: stakes along the top with wire between
    void pickets(const Way& way, glm::vec3 paint, float lost, float high = 1.12f);  // a front yard's
    void rails(const Way& way);                                                // split cedar, for a field
    void wire(const Way& way, float high = 1.35f, const char* sign = nullptr);  // four strands of barbed wire on whatever posts there were, and a plate on some of them
    void ropes(const Way& way);                                                // the engineer's: stakes with white heads, a rope, red rag
    void thorn(const Way& way, float high, float thick = 0.45f);               // a hedge, dead thirty years
    void ironGate(glm::vec2 a, glm::vec2 b, float high, float ajar = 0);       // two leaves. ajar: how far both stand open, radians
    void farmGate(glm::vec2 a, glm::vec2 b, float ajar = 0);                   // five bars and a brace, hung at a. ajar: how far it stands open, radians
    void pipeGate(glm::vec2 a, glm::vec2 b);                                   // the water company's: two pipes, a red disc and a lock
    void boards(const Way& way, float high, glm::vec3 paint);                  // planks edge to edge, too high to look over
    void barricade(glm::vec2 a, glm::vec2 b);                                  // a road closed by the state: planks on trestles
    void heap(glm::vec2 at, glm::vec2 half, float high, float yaw = 0);        // a house that has come down: joists, boards, brick
    void fallen(glm::vec2 foot, glm::vec2 top, float r);                       // a tree across the way
    void boulders(const Way& way, float size);
    void stop(glm::vec2 a, glm::vec2 b, float r);                              // only what keeps him out

private:
    glm::vec3 on(glm::vec2 p, float up = 0) const;
    void strand(glm::vec3 a, glm::vec3 b, float sag, float r, Material mat, glm::vec3 tint, bool barbs);
    void rag(glm::vec3 at, glm::vec3 color, float len);
    // f(from, to, yaw, length) for each straight piece
    template <class F> void each(const Way& way, F f);

    Place& place_;
    Rng rng_;
};
