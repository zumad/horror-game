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
    Engine, Tick, CarDoor, Door, IronDoor, Keys, KeyTurn, KeyStuck,  // the gatehouse
    Count,
};

// How loud each of the endless sounds should be. The mixer glides toward these.
struct Ambience {
    float wind = 0, drone = 0, well = 0, line = 0, water = 0, rain = 0, buzz = 0;
    float room = 0;  // 0 open air, 1 the stone room's echo
};

class Audio {
public:
    Audio();
    ~Audio();
    // Without a device the mixer still runs through render(), which is how tests listen.
    void start(bool device);
    void volume(float v);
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
