#pragma once
#include "laboratory.hpp"
#include <cstdint>
#include <memory>

namespace sound {
constexpr int rate=48000;
struct State {
    Area room=Area::Reflection;
    glm::vec3 eye{};
    glm::ivec3 power{};
    unsigned rack=0, doors=0, links=0;
    float dial=0, charge=0, pan=0, proximity=0;
    float beamPan=0, beamGain=0, doorPan=0, doorGain=1;
    bool moving=false, blocked=false, snapped=false;
};
State listen(const Laboratory&,glm::vec3 forward);

// Identical mixer for the device queue and offline regression renders.
class Mixer {
    struct Voice { float age=0, length=0, hz=0, gain=0, sweep=0, noise=0, pan=0; };
    std::array<Voice,40> voices{};
    unsigned slot=0, random=17;
    State last{};
    bool started=false;
    float phase=0, score=-1;
    // Asymmetric early reflections, in samples at 48 kHz.
    std::array<float,4096> roomTail{};
    unsigned cursor=0;
    float beamPhase=0, beamLevel=0, beamBalance=0, wet=0;
    float distance=0, tick=0, fan=0, hum=0, pitch=0, air=0, volume=0, balance=0;
    void note(float hz,float gain,float length,float sweep=0,float noise=0,float delay=0,float pan=0);
public:
    void observe(State s);
    void render(int16_t* stereo,int frames,float level,float film=-1);
};
class Player {
    struct Device;
    std::unique_ptr<Device> device;
    Mixer mixer;
public:
    Player();
    ~Player();
    bool available() const;
    void update(State,float level,float film,bool reset);
};
}
