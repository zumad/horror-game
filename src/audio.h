// Every sound is synthesized at start-up and mixed here; there are no sound files.
#pragma once
#include <memory>
#include <string>
#include <vector>

#include <glm/glm.hpp>

enum class Sound {
    StepMud, StepSilt, StepSplash, StepWood, StepStone,  // each has four variants, picked at random
    Drip, Groan, Click, Page, Pencil, Ring, PickUp, HangUp, Laugh, Swell, Cloth, Metal,
    Bell, Car, Pipe, Glass, Drawer, SignOff,  // the office
    ShopBell, China, Pour, RunOut,  // the diner
    Engine, Tick, CarDoor, Door, IronDoor, Keys, KeyTurn, KeyStuck,  // the gatehouse
    Drag, Dial,  // the post office
    Chalk, Lid, DeepBell, Gasp,  // the schoolroom
    Church, Rope, Knock, Creak,  // the meetinghouse
    Feet,  // the Hale place
    Siren,  // six o'clock, up on the dam
    Count,
};

// How loud each of the endless sounds should be. The mixer glides toward these.
struct Ambience {
    float wind = 0, drone = 0, well = 0, line = 0, water = 0, rain = 0, buzz = 0;
    float juke = 0, grill = 0, wall = 0;  // the diner, and how much wall there is between
    float hearth = 0;  // a fire indoors
    float room = 0;  // 0 open air, 1 the stone room's echo
    float under = 0;  // 1: his ears are under water
};

class Audio {
public:
    Audio();
    ~Audio();
    // Without a device the mixer still runs through render(), which is how tests listen.
    void start(bool device);
    void volume(float v);
    void weather(float v);  // how loud the rain and the wind are, 1 as they were meant
    void listener(glm::vec3 pos, glm::vec3 right);
    void ambience(const Ambience& a);
    void play(Sound s, float gain = 1, float pitch = 1);
    void playAt(Sound s, glm::vec3 at, float gain = 1, float pitch = 1);
    void stop(Sound s);
    void render(float* stereo, int frames);
    static constexpr int kRate = 48000;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
