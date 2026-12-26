#include "sound.hpp"
#include <algorithm>
#include <cmath>
#include <glm/geometric.hpp>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <mmsystem.h>
#endif

namespace sound {
State listen(const Laboratory& game,glm::vec3 forward){
    auto& s=game.scene();
    State a;
    a.room=game.area();
    a.eye=game.eye();
    a.rack=game.rack();
    a.power=s.power;
    a.doors=game.reflectionUnlocked()+2*game.filterUnlocked()+4*game.prismUnlocked();
    a.links=a.room==Area::Core ? (s.mix.r>0)+2*(s.mix.g>0)+4*(s.mix.b>0) :
            a.room==Area::Prism ? s.split()+2*s.selected()+4*(s.guidedHits>0) : 0;
    a.moving=game.moving();
    if(game.active()!=Control::None) a.dial=game.optics()[game.active()];
    a.snapped=game.snapped();
    a.charge=s.charge;
    a.blocked=s.playerInBeam;
    constexpr glm::vec3 machines[]={{.4f,1.4f,-.3f},{3,2,-16},{4,1,-26},lab::prismCenter,lab::reactor};
    glm::vec3 right(-forward.z,0,forward.x);
    right/=std::max(.001f,glm::length(right));
    auto pan=[&](glm::vec3 delta){ return glm::dot(delta,right)/(.6f+glm::length(delta)); };
    glm::vec3 d=machines[int(a.room)]-a.eye;
    Control device=game.active();
    if(device==Control::None) device=game.aimedControl(forward);
    if(device!=Control::None){
        for(const auto& b:s.boxes) if(b.control==device){ d=b.center-a.eye; break; }
    }
    a.pan=pan(d);
    a.proximity=1/(1+.09f*glm::dot(d,d));
    glm::vec3 gate=a.room==Area::Prism?glm::vec3(lab::prismExitX,1.5f,lab::prismExitZ):
                   a.room==Area::Filter?glm::vec3(lab::finalExitX,1.5f,lab::finalExitZ):
                   glm::vec3(lab::exitX,1.5f,-8.36f);
    a.doorPan=pan(gate-a.eye);
    a.doorGain=1/(1+.014f*glm::dot(gate-a.eye,gate-a.eye));
    // Use the closest point on each *finite* visible path. Max avoids a
    // 201-fold gain increase when the spectral samples overlap.
    const std::size_t bounds[]={0,s.spectrumStart,s.spectrumStart,s.prismStart,s.coreStart,s.beams.size()};
    for(auto i=bounds[int(a.room)];i<bounds[int(a.room)+1];++i){
        auto& beam=s.beams[i];
        if(beam.inGlass) continue;
        auto axis=beam.end-beam.start;
        float t=std::clamp(glm::dot(a.eye-beam.start,axis)/std::max(.000001f,glm::dot(axis,axis)),0.f,1.f);
        auto delta=beam.start+axis*t-a.eye;
        float power=std::min(1.f,glm::length(beam.color));
        float gain=power/(1+2.8f*glm::dot(delta,delta));
        if(gain>a.beamGain){ a.beamGain=gain; a.beamPan=pan(delta); }
    }
    return a;
}

void Mixer::note(float hz,float gain,float len,float sweep,float noise,float delay,float pan){
    voices[slot++%voices.size()]={-delay,len,hz,gain,sweep,noise,pan};
}
void Mixer::observe(State a){
    if(!started){ last=a; started=true; }
    distance+=glm::length(a.eye-last.eye);
    if(distance>=1.34f){
        distance=std::fmod(distance,1.34f);
        bool bridge=a.room==Area::Observation;
        note(bridge?170:114,.128f,.146f,-70,.55f);
        note(bridge?711:320,.045f,.093f,0,.68f,.038f);
    }
    if(a.room==last.room){
        if(a.rack!=last.rack){
            note(455,.13f,.085f,-90,.37f,0,a.pan);
            note(a.rack>last.rack?1520:986,.076f,.28f,0,0,.047f,a.pan);
        }
        for(int i=0;i<3;++i){
            if(a.power[i]>last.power[i]) note(330+i*110,.13f,.22f,80);
            if((a.links&~last.links)&(1<<i)) note(523+i*131,.106f,.32f,0,0,0,(i-1)*.45f);
        }
    }
    if((a.moving || a.dial!=last.dial) && tick<=0){ note(284,.063f,.055f,-44,.54f,0,a.pan); tick=.075f; }
    if(a.snapped && !last.snapped) note(932,.074f,.14f,0,0,0,a.pan);
    if((a.blocked && !last.blocked) || (last.charge>0 && a.charge==0)) note(303,.105f,.25f,-196,.12f);
    if(a.doors&~last.doors){
        float delay=a.doors==1?.85f:0;
        for(int i=0;i<3;++i) note(440*(1+.25f*i),.138f,.69f,0,0,i*.115f);
        note(80,.142f*a.doorGain,.69f,81,.35f,delay,a.doorPan);
        note(94,.167f*a.doorGain,.18f,-55,.52f,delay+.64f,a.doorPan);
    }
    last=a;
}

void Mixer::render(int16_t* out,int frames,float level,float film){
    constexpr float dt=1.f/rate, tau=6.2831853f;
    constexpr float motors[]={98,65.406f,130.813f,82.407f,55};
    tick-=frames*dt;
    if(film<0 || score<0 || std::abs(film-score)>.16f) score=film;
    film=score;
    if(score>=0) score+=frames*dt;
    for(int k=0;k<frames;++k){
        random=random*1664525u+1013904223u;
        float n=float(random>>8)/8388608.f-1;
        fan+=.018f*(n-fan);
        air+=.0002f*((last.room==Area::Observation?.38f:.092f)-air);
        pitch+=.00018f*(motors[int(last.room)]-pitch);
        balance+=.001f*(last.pan-balance);
        hum=std::fmod(hum+pitch*dt,1.f);
        float motor=(.018f+.026f*last.proximity)*(std::sin(tau*hum)+.37f*std::sin(2*tau*hum));
        float l=air*fan+motor*(1-.6f*balance),r=air*fan+motor*(1+.6f*balance);
        beamLevel+=.001f*(last.beamGain-beamLevel);
        beamBalance+=.001f*(last.beamPan-beamBalance);
        beamPhase=std::fmod(beamPhase+dt*392.f,1.f);
        float beam=beamLevel*(.014f*std::sin(tau*beamPhase)+.036f*fan);
        l+=beam*(1-beamBalance);
        r+=beam*(1+beamBalance);
        if(last.charge>0 && last.charge<1){
            phase=std::fmod(phase+dt*(196+216*last.charge),1.f);
            float tone=.064f*std::sin(tau*phase);
            l+=tone; r+=tone;
        }
        for(auto& v:voices){
            if(v.age>=v.length) continue;
            float t=v.age;
            v.age+=dt;
            if(t<0) continue;
            float env=std::min(1.f,t*420)*std::pow(1-t/v.length,3.f);
            float s=v.gain*env*((1-v.noise)*std::sin(tau*t*(v.hz+.5f*v.sweep*t))+v.noise*n);
            l+=s*(1-v.pan); r+=s*(1+v.pan);
        }
        // Short, damped wall returns on effects only. Keep film audio dry.
        constexpr float sends[]={.12f,.22f,.105f,.082f,.19f};
        wet+=.0005f*(sends[int(last.room)]-wet);
        float left=roomTail[(cursor-913u)&4095u], right=roomTail[(cursor-1427u)&4095u];
        float late=roomTail[(cursor-2753u)&4095u];
        roomTail[cursor]=.5f*(l+r)+.24f*late+.085f*(left+right);
        cursor=(cursor+1)&4095u;
        l+=wet*(left+.45f*late);
        r+=wet*(right+.45f*late);
        if(film>=0){
            // Four overlapping chords, synchronized to the shots even after a seek.
            constexpr float notes[][4]={{110,165,220,329.63f},{130.81f,196,246.94f,392},
                                       {87.307f,174.61f,261.63f,440},{130.81f,196,329.63f,523.25f}};
            for(int j=0;j<4;++j) for(int i=0;i<4;++i){
                float t=film+k*dt-3*j-.185f*i;
                if(t<0 || t>=4.5f) continue;
                float a=t*tau*notes[j][i],env=std::min(t*6,1.f)*(1-t/4.5f);
                float s=.077f*env*env*(std::sin(a)+.27f*std::sin(a*2.002f));
                l+=s*(i%2?.76f:1); r+=s*(i%2?1:.76f);
            }
        }
        volume+=.004f*(level-volume);
        *out++=int16_t(32767*std::tanh(l*volume));
        *out++=int16_t(32767*std::tanh(r*volume));
    }
}
#ifdef _WIN32
struct Player::Device {
    static constexpr int frames=768;
    HWAVEOUT handle=nullptr;
    struct Block { WAVEHDR header{}; int16_t pcm[frames*2]{}; };
    std::array<Block,4> blocks{};
    unsigned head=0;
    bool ready=false;
    Device(){
        WAVEFORMATEX format{WAVE_FORMAT_PCM,2,rate,4*rate,4,16,0};
        if(waveOutOpen(&handle,WAVE_MAPPER,&format,0,0,CALLBACK_NULL)!=MMSYSERR_NOERROR) return;
        for(auto& b:blocks){
            b.header.lpData=reinterpret_cast<char*>(b.pcm);
            b.header.dwBufferLength=sizeof b.pcm;
            if(waveOutPrepareHeader(handle,&b.header,sizeof(WAVEHDR))) return;
        }
        ready=true;
    }
    ~Device(){
        if(!handle) return;
        waveOutReset(handle);
        for(auto& b:blocks) if(b.header.dwFlags&WHDR_PREPARED)
            waveOutUnprepareHeader(handle,&b.header,sizeof(WAVEHDR));
        waveOutClose(handle);
    }
};
#else
struct Player::Device { bool ready=false; };
#endif
Player::Player():device(std::make_unique<Device>()){}
Player::~Player()=default;
bool Player::available() const {return device->ready;}
void Player::update(State a,float level,float film,bool reset){
#ifdef _WIN32
    auto& d=*device;
    if(!d.ready) return;
    if(reset){ waveOutReset(d.handle); mixer=Mixer{}; }
    mixer.observe(a);
    for(unsigned i=0;i<d.blocks.size();++i){
        auto& b=d.blocks[d.head];
        if(b.header.dwFlags&WHDR_INQUEUE) break;
        mixer.render(b.pcm,d.frames,level,film);
        if(film>=0) film+=float(d.frames)/rate;
        if(waveOutWrite(d.handle,&b.header,sizeof(WAVEHDR))){ d.ready=false; break; }
        d.head=(d.head+1)%d.blocks.size();
    }
#endif
}
}
