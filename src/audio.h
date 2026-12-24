// Every sound is built at start-up, from short recordings or from nothing, and mixed here. The voices are recordings too.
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

// How somebody is heard.
enum class Heard {
    Inside,  // in his own head: close, dry, and nothing in the room touches it
    Self,    // his own voice, out loud
    Wire,    // on the telephone
    There,   // from where they are
    Behind,  // the same, with a wall in between
    Well,    // up forty feet of wet stone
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
    void stopAll();  // everything that happens once, not the ambience or the speech
    // Says a recorded line (assets/voices/name.mp3) and returns how long it is, 0 when there is no recording.
    // Whoever was speaking stops.
    float speak(const std::string& name, Heard how, glm::vec3 at = {}, float gain = 1);
    void hush();             // stops whoever is speaking
    void holdSpeech(bool on);  // the pause menu
    void voices(float v);    // how loud they are, 1 as they were meant
    float mouth() const;     // how far open the mouth of whoever is speaking is, 0 to 1
    void render(float* stereo, int frames);
    static constexpr int kRate = 48000;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
