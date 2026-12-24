// A person made in Blender (tools/people): one mesh on a few bones, with a painted face.
#pragma once
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

struct Figure {
    static constexpr int kBones = 48;       // as many as the shaders hold
    static constexpr float kReach = 0.06f;  // the farthest a blink, an open mouth or a mood moves anything, meters

    struct Bone {
        std::string name;
        int parent;
        glm::vec3 at;      // where it turns, as the person was built
        glm::mat3 frame;   // for arms: x out of the bend, y along. For hands: x out of the palm, y along the fingers
        glm::quat other;   // for fingers: from the way they were built to the other thing they do
    };
    struct Point {
        glm::vec3 p;
        int16_t n[3];
        uint16_t material, uv[2];
        uint8_t tint[4], bones[4], weights[4];
        int16_t blink[4], jaw[4], mood[4];
    };
    std::string name;
    std::vector<Bone> bones;
    std::map<std::string, glm::vec3> spots;
    std::vector<Point> v;
    std::vector<uint32_t> i;

    static Figure load(const std::string& name);  // assets/people/<name>.fig
    int bone(const std::string& called) const;

    // How somebody holds themselves at one moment: a matrix for every bone, all of them still to begin with.
    struct Pose {
        std::vector<glm::mat4> bones;
        float blink = 0, jaw = 0;  // 0..1
        float grief = 0, afloat = 0, sway = 0;  // the other face this one can make, hair under water, and where it is in its drifting
    };
    Pose still() const { return {std::vector<glm::mat4>(bones.size(), glm::mat4(1))}; }
    // The head goes left and up by these, the neck shares it, and the eyes look at a point (in the figure's own place).
    void face(Pose& pose, float left, float up, float roll, glm::vec3 gaze) const;
    // The Told in their pews: left by this much in all, each joint of the back and the neck a little more than the one below, and the head to one side.
    void round(Pose& pose, float left, float up, float tilt) const;
    // An arm to a wrist and a way to hold the hand. side: 'l' or 'r'. grip: 0 as built, 1 the other way.
    void arm(Pose& pose, char side, glm::vec3 wrist, glm::vec3 fingers, glm::vec3 palm, glm::vec3 pole, float grip) const;
};
