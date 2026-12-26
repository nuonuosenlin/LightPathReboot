#pragma once
#include "laboratory.hpp"
#include "profile.hpp"
#include <filesystem>
#include <glm/vec2.hpp>
#include <glm/vec4.hpp>
#include <string>

struct Interface {
    const Scene& s;
    const lab::Optics& optics;
    Area room;
    Control focus=Control::None, active=Control::None;
    lab::Rack rack=0;
    bool open=false, tuning=false, snapped=false, looking=true, overview=false;
    bool guide=true, help=false, record=false, blocker=false;
    int hover=-1, volume=8;
    bool experiment=false, bankB=false;
    const Profile* settings=nullptr;
    int menu=-1;
    bool saveError=false;
    bool precision=false, advanceHint=false, resetHints=false;
    float target=0, unlockTime=-1;
    glm::vec3 eye{}, forward{};
};

class Hud {
    using Color=glm::vec4;
    using Text=std::wstring;
    struct Vertex {glm::vec2 pos,uv; Color color;};
    std::vector<Vertex> vertices;
    unsigned program=0,vao=0,buffer=0,atlas=0;
    float w=0,h=0,scale=1;
    void rect(float,float,float,float,Color,int glyph=-1);
    void panel(float,float,float,float);
    float width(const Text&,float);
    void text(float,float,const Text&,float,Color,float align=0);
    void key(float,float,const Text&);
    Control hintDevice=Control::None;
    int hintLevel=0;
    void hint(const Interface&,Control);
    void task(const Interface&);
    void target(const Interface&,Control);
    void dial(const Interface&);
    void filters(const Interface&);
    void manual(const Interface&);
    void pauseMenu(const Interface&);
public:
    explicit Hud(const std::filesystem::path&);
    ~Hud();
    Hud(const Hud&)=delete;
    Hud& operator=(const Hud&)=delete;
    void draw(int,int,const Interface&);
};
