// People: heads with eyes that look and mouths that open, hands, and arms that reach.
// Everyone faces +z. Their right is -x.
#pragma once
#include <vector>

#include "geometry.h"

struct Features {
    float wide = 1, jaw = 1, chin = 1, fat = 0;    // 1 is an average man
    float brow = 1, cheek = 1, shorter = 1;        // shorter: from the mouth to the chin
    float nose = 1, noseWide = 1;
    float lips = 1, mouth = 1, smile = 0;
    float eyes = 1, droop = 0;                     // how large, and how heavy the lids are
    float age = 0;                                 // 0: thirty, 1: eighty
    float neck = 1;
    glm::vec3 skin{0.56f, 0.375f, 0.295f}, lip{0.42f, 0.21f, 0.18f}, iris{0.16f, 0.20f, 0.22f}, browHair{0.05f, 0.035f, 0.025f};
    float beard = 0, blush = 0, lash = 1;
    float bushy = 1;
};

// The head's own frame: the origin is the chin's height at the middle of the skull. Eyes at y = 0.116.
struct Head {
    Mesh skin;                       // with ears, neck, teeth and eyebrows
    Mesh eye, lid;                   // around their own middle, looking along +z. The lid is open at rest
    glm::vec3 eyeAt[2];              // left and right of the picture: -x, +x
    glm::vec3 hinge{0, 0.088f, 0.012f};  // of the jaw
    static constexpr float kShut = -0.026f;     // the jaw, with the lips together
    static constexpr float kLidShut = 0.78f;    // the lid, closed, radians
    glm::vec3 turn{0, 0.02f, -0.025f};          // where the neck lets it turn
};
Head head(const Features& f, float cell = 0.00175f);

// The bare skull shape, for hair and hats to sit on.
float skull(const Features& f, glm::vec3 p);
// Hair: its whole shape, and how deep each point lies between two locks, 0..1.
Mesh hair(const std::function<float(glm::vec3)>& shape, const std::function<float(glm::vec3)>& parting, glm::vec3 color, float cell = 0.0024f);

// A right hand: the wrist at the origin, fingers along -y, palm toward +z, thumb toward -x.
struct Grip { float curl[3] = {0.18f, 0.28f, 0.20f}; float spread = 0.06f, thumb = 0.3f; };
Mesh hand(const Grip& g, float size, glm::vec3 skin, glm::vec3 nails, float age = 0, float cell = 0.0019f);

// Where a hand goes: its wrist, which way the fingers point, which way the palm looks.
glm::mat4 handAt(glm::vec3 wrist, glm::vec3 fingers, glm::vec3 palm);

// Along -y from the origin.
Mesh limb(float length, float r0, float r1, float bulge, Material m, glm::vec3 tint, float folds, uint32_t seed);

// Two bones from the shoulder to a wrist, elbow pushed toward `pole`. Each bone hangs along its own -y.
struct Reach { glm::mat4 upper, lower; };
Reach reach(glm::vec3 shoulder, glm::vec3 wrist, float upper, float lower, glm::vec3 pole);
