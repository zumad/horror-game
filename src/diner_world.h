// The diner on the ridge at New Harken: every light on, and dark where the lake ought to be.
// The room runs along x, around the origin. The windows, the door and the lot are in front (+z).
#pragma once
#include <cmath>

#include "place.h"
#include "renderer.h"

struct DinerPlace : Place {
    static constexpr float kX = 5.2f, kBack = -2.0f, kFront = 2.2f, kWall = 0.15f;  // inside
    static constexpr float kLot = -0.45f, kSill = 0.95f, kHead = 1.98f;             // the ground outside, the windows
    static constexpr float kDoor0 = 3.50f, kDoor1 = 4.40f, kDoorTop = 2.06f;
    static constexpr float kCounter = 0.965f, kTable = 0.745f;                      // their tops
    enum Who { Dot, Earl, Harry, Husband };  // Husband: Earl again, turned round with her mug in his hands
    enum Prop : size_t { Pot, Cup, Coffee, Stream, FrontDoor, Named, PropCount };  // Named: the mug with BETTY on it

    glm::mat4 stand[3];                      // where each of the three is, facing +z of their own
    glm::vec3 eyes[3];                       // between them, in their own frame, looking straight ahead
    glm::vec3 cold{0}, dotHome{0}, stool{0}; // the second cup, where Dot's feet are, Walt's stool
    glm::vec3 mugs[10], juke{0}, grill{0}, clock{0};
    glm::vec3 beside{0};                     // where he gets out of the car
    const glm::vec3 booth{-0.55f, kLot, 5.0f};  // the telephone, out in front. Whoever uses it looks in at the windows
    bool open = false;                       // the door

    // How the three of them hold themselves at this moment.
    struct Acting {
        struct Face {
            glm::vec2 turn{0};    // of the head: left, up
            glm::vec3 gaze{0};    // what the eyes are on, in the room
            float jaw = 0, blink = 0, breath = 0;
        } face[3];
        struct Arm {
            glm::vec3 wrist{0.17f, 0.992f, 0.33f}, fingers{-0.35f, -0.06f, 1}, palm{0, -1, 0};  // in her own frame, for her left
            float grip = 0;       // 0: a hand lying on something, 1: round something. The right never lets go of the pot
        } arm[2];                 // Dot's: left, right. The right is given as it is, not mirrored
        glm::vec3 dot{0};         // where she stands
        float dotTurn = 0, lean = 0;
        float ring = 0;           // how Earl's fingers have it turned
    };
    std::vector<View::Person> pose(const Acting& a) const;
    glm::mat4 standing(const Acting& a, int who) const;
    glm::vec2 facing(const Acting& a, int who, glm::vec3 point) const;  // how far the head has to turn

    void build();
    bool inside(glm::vec3 p) const override { return std::abs(p.x) < kX + 0.1f && p.z > kBack - 0.1f && p.z < kFront + 0.08f; }
    float groundAt(glm::vec2 p) const override;
    glm::vec2 walk(glm::vec2 from, glm::vec2 to, float r) const override;
    Hit cast(glm::vec3 origin, glm::vec3 dir) const override;

private:
    void buildShell();
    void buildFront();
    void buildCounter();
    void buildBack();
    void buildBooths();
    void buildRight();
    void lakeView(glm::mat4 at);
    void buildOutside();
    void buildTelephone();
    void buildPeople();
    void write(const std::string& s, glm::mat4 at, float h, glm::vec3 color) { decals.push_back({s, at, h, color}); }
};
