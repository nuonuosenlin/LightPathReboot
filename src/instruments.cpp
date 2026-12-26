#include "scene.hpp"
#include <glm/trigonometric.hpp>
#include <glm/gtc/constants.hpp>

namespace {
using glm::vec3;
constexpr vec3 iron{.048f,.071f,.095f}, steel{.36f,.44f,.51f}, enamel{.74f,.81f,.84f};
constexpr vec3 cyan{.16f,.84f,1}, brass{.95f,.41f,.082f};

// Local Y is vertical, +Z faces the operator. Round stock uses diameter and length.
struct Assembly {
    Scene& s;
    vec3 origin;
    float yaw=0;
    vec3 at(vec3 p) const {
        float c=glm::cos(yaw), t=glm::sin(yaw);
        return origin+vec3(c*p.x+t*p.z,p.y,c*p.z-t*p.x);
    }
    Box& panel(vec3 p, vec3 size, vec3 color, float glow=0) const {
        s.details.push_back({at(p),size,color,yaw,glow});
        auto& b=s.details.back();
        b.bevel=true;
        b.material=color==brass?Material::Copper:color==steel?Material::Aluminium:
                   color==iron?Material::Steel:Material::Coating;
        b.roughness=.32f;
        b.metalness=color==enamel ? .14f : .64f;
        return b;
    }
    Box& stock(vec3 p,float diameter,float length,vec3 color,Axis axis=Axis::Y,
               float glow=0,Mesh mesh=Mesh::Cylinder) const {
        auto& b=panel(p,{diameter,length,diameter},color,glow);
        b.axis=axis;
        b.mesh=mesh;
        return b;
    }
    void number(int n,float y,float z) const {
        panel({0,y,z},{.30f,.145f,.018f},iron);
        // Raised seven-segment serial, 01 to 08.
        constexpr int mask[]={63,6,91,79,102,109,125,7,127};
        for(int digit=0;digit<2;++digit){
            float x=digit?.053f:-.053f;
            const vec3 path[]={{0,.05f,0},{.032f,.025f,0},{.032f,-.025f,0},{0,-.05f,0},
                               {-.032f,-.025f,0},{-.032f,.025f,0},{0,0,0}};
            for(int i=0;i<7;++i) if(mask[digit?n:0] & (1<<i))
                panel(vec3(x,y,z+.012f)+path[i],i%3 ? vec3(.011f,.046f,.007f)
                      : vec3(.063f,.011f,.007f),enamel,.46f).bevel=false;
        }
    }
};
}

void lab::instrumentDetails(Scene& s)
{
    s.details.reserve(620);
    auto mount=[&](float x,float z,float yaw,int id){
        Assembly base{s,{x,0,z}};
        bool first=id==2;
        float y=first?.76f:.86f;
        base.stock({0,y+.023f,0},first?1.1f:.814f,.052f,iron);
        base.stock({0,y+.056f,0},first?1.f:.78f,.024f,steel);
        base.stock({0,y+.075f,0},.60f,.02f,cyan,Axis::Y,.82f);
        base.stock({0,y+.088f,0},.58f,.04f,iron);
        base.stock({0,(y+1.036f)*.5f,0},.29f,1.036f-y,steel);
        base.stock({0,1.004f,0},.36f,.056f,brass);
        base.number(id,first?.535f:.42f,first?.48f:.419f);
        for(int i=0;i<48;++i){
            Assembly scale=base;
            scale.yaw=glm::radians(i*7.5f);
            scale.panel({0,y+.069f,first?.405f:.34f},{.014f,.004f,i%3?.037f:.072f},
                        i%3?iron:enamel,i%3?0:.43f).bevel=false;
        }
        // Fixed mounting bolts and a recessed rotary encoder housing.
        for(float side:{-1.f,1.f}){
            base.stock({side*.27f,y+.032f,0},.062f,.025f,steel);
            base.stock({side*.27f,y+.047f,0},.031f,.006f,iron);
        }
        base.panel({0,y-.11f,.29f},{.27f,.14f,.11f},iron);
        for(int i=0;i<3;++i)
            base.stock({-.074f+i*.074f,y-.11f,.354f},.038f,.024f,brass,Axis::Z);
        Assembly head{s,base.origin,yaw};
        head.panel({-.30f,y+.095f,0},{first?.27f:.15f,.021f,.042f},brass,.68f);
        for(float side : {-1.f,1.f}){
            head.panel({0,1.44f,side*.458f},{.151f,.82f,.089f},steel);
            head.panel({-.062f,1.44f,side*.403f},{.026f,.682f,.021f},enamel);
            head.panel({0,1.44f+side*.349f,0},{.135f,.032f,.82f},enamel);
            head.panel({.07f,1.44f,side*.307f},{.058f,.73f,.05f},steel);
            head.stock({0,1.44f,side*.509f},.185f,.042f,iron,Axis::Z);
            head.stock({0,1.44f,side*.534f},.12f,.018f,brass,Axis::Z);
            head.stock({0,1.44f,side*.545f},.065f,.012f,steel,Axis::Z);
            for(float v : {1.12f,1.76f})
                head.stock({-.078f,v,side*.458f},.04f,.014f,iron,Axis::X);
        }
        head.panel({.085f,1.443f,0},{.09f,.157f,.72f},iron);
        for(int i=-4;i<=4;++i)
            head.panel({.133f,1.443f,i*.06f},{.009f,.094f,.024f},steel);
        head.panel({0,1.03f,0},{.265f,.106f,.55f},steel);
        for(float side:{-1.f,1.f}){
            head.stock({.12f,1.44f,side*.36f},.077f,.094f,iron,Axis::X);
            head.stock({.178f,1.44f,side*.36f},.09f,.024f,brass,Axis::X);
        }
    };

    auto source=[&](vec3 aperture,vec3 light,int id){
        Assembly a{s,aperture};
        a.stock({-.54f,0,0},.47f,.88f,iron,Axis::X);
        a.stock({-.76f,0,0},.54f,.44f,enamel,Axis::X);
        a.stock({-.98f,0,0},.487f,.073f,steel,Axis::X);
        for(int j=0;j<7;++j)
            a.stock({-.505f+j*.049f,0,0},.546f,.022f,j==0?brass:steel,Axis::X);
        a.stock({-.147f,0,0},.455f,.036f,light,Axis::X,1.6f);
        a.stock({-.083f,0,0},.42f,.106f,steel,Axis::X);
        a.stock({-.037f,0,0},.36f,.063f,iron,Axis::X);
        a.stock({-.018f,0,0},.25f,.033f,light,Axis::X,1.15f,Mesh::Ring);
        a.stock({-.014f,0,0},.186f,.027f,light,Axis::X,3.3f);
        a.panel({-.94f,-.23f,0},{.14f,.16f,.24f},iron);
        for(float z:{-.066f,.066f}){
            a.stock({-1.026f,-.23f,z},.058f,.06f,steel,Axis::X);
            a.stock({-1.071f,-.23f,z},.043f,.044f,iron,Axis::X);
        }
        a.panel({-.74f,.262f,0},{.31f,.065f,.152f},iron);
        a.panel({-.74f,.3f,0},{.24f,.019f,.06f},brass,1.32f);
        a.panel({-.62f,-.425f,0},{.52f,.44f,.535f},steel);
        Assembly support{s,a.at({-.62f,0,0})};
        support.number(id,-.48f,.27f);
        for(float side : {-1.f,1.f}){
            support.panel({side*.221f,-.43f,.27f},{.034f,.345f,.026f},iron);
            support.stock({side*.221f,-.545f,.286f},.023f,.012f,brass,Axis::Z);
        }
    };
    source(s.beams.front().start,cyan,1);
    source(s.beams[s.spectrumStart].start,enamel,4);

    auto detector=[&](vec3 p,float yaw,bool on,int id){
        Assembly a{s,p,yaw};
        vec3 status=on?cyan:brass;
        a.stock({0,0,-.103f},.81f,.155f,iron,Axis::Z);
        a.stock({0,0,-.06f},.765f,.081f,enamel,Axis::Z,0,Mesh::Ring);
        a.stock({0,0,-.039f},.617f,.063f,status,Axis::Z,on?1.9f:.35f,Mesh::Ring).pulse=on;
        a.stock({0,0,-.036f},.49f,.054f,steel,Axis::Z,0,Mesh::Ring);
        a.stock({0,0,-.022f},.393f,.041f,iron,Axis::Z);
        a.stock({0,0,-.01f},.332f,.02f,status,Axis::Z,on?2.1f:.34f);
        auto& lens=a.panel({0,0,.001f},{.398f,.398f,.064f},cyan);
        lens.mesh=Mesh::Sphere;
        lens.opacity=.17f;
        lens.roughness=.07f;
        for(int i=0;i<12;++i){
            float t=i*glm::two_pi<float>()/12;
            a.stock({.355f*glm::sin(t),.355f*glm::cos(t),-.017f},.027f,.015f,iron,Axis::Z);
        }
        for(float side:{-1.f,1.f}){
            a.panel({side*.37f,-.22f,-.12f},{.055f,.13f,.15f},steel);
            a.stock({side*.37f,-.22f,-.03f},.035f,.022f,iron,Axis::Z);
        }
        a.number(id,-.548f,id==3?-.185f:-.04f);
    };
    // Derive the visible axes and apertures from the actual optical faces.
    const Box* pane=nullptr;
    for(const Box& b : s.boxes){
        if(b.surface==Surface::Mirror){
            auto pivot=b.center-mirrorNormal(b.yaw)*(mirrorFaceOffset-b.size.x*.5f);
            int id=b.control==Control::Mirror?2:b.control==Control::Relay?5:6;
            mount(pivot.x,pivot.z,b.yaw,id);
        } else if(b.surface==Surface::Receiver){
            if(b.size.x>b.size.z){
                detector(b.center+vec3(0,0,b.size.z*.5f),0,s.receiverActive,3);
            } else {
                detector(b.center-vec3(b.size.x*.5f,0,0),-glm::half_pi<float>(),s.filterReceiverActive,8);
                Assembly rear{s,b.center,glm::half_pi<float>()};
                rear.panel({0,.17f,.236f},{1.52f,.73f,.058f},iron);
                for(int i=-1;i<=1;++i){
                    rear.panel({i*.48f,.17f,.27f},{.436f,.55f,.042f},steel);
                    for(int j=0;j<6;++j)
                        rear.panel({i*.48f,.018f+j*.061f,.299f},{.36f,.031f,.028f},iron);
                }
                auto& led=rear.panel({0,.415f,.293f},{1.26f,.025f,.02f},
                                     s.filterReceiverActive?cyan:brass,1.4f);
                led.pulse=s.filterReceiverActive;
                rear.number(8,-.49f,.646f);
            }
        } else if(b.surface==Surface::Glass && b.control==Control::Filter) pane=&b;
    }
    if(!pane) return;
    Assembly filter{s,pane->center};
    filter.number(7,-.96f,1.077f);
    for(float side : {-1.f,1.f}){
        filter.stock({0,0,side*.70f},.074f,1.07f,iron);
        for(float y : {-.405f,.412f}){
            filter.panel({0,y,side*.603f},{.242f,.134f,.206f},iron);
            for(float x : {-1.f,1.f}){
                filter.stock({x*.122f,y,side*.603f},.085f,.028f,brass,Axis::X);
                filter.stock({x*.14f,y,side*.603f},.044f,.017f,steel,Axis::X);
            }
        }
        filter.panel({0,side*.456f,0},{.074f,.024f,1.17f},pane->transmission,.65f);
        for(int i=0;i<3;++i){
            vec3 color(.036f);
            color[i]=.72f;
            filter.stock({side*.276f,-.74f,.78f+i*.061f},.025f,.707f,color);
            filter.stock({side*.276f,-.40f,.78f+i*.061f},.043f,.064f,steel);
        }
    }
    // Service ducts follow existing ceiling rails, clear of the window sightlines.
    for(bool second : {false,true}){
        float length=second?11.45f:11.8f;
        float height=second?4.46f:4.70f;
        for(float x : {-1.f,1.f}){
            Assembly rail{s,{second?3.2f+x*2.35f:x*3.8f,height,second?-25.35f:0.f}};
            rail.panel({0,.086f,0},{.43f,.15f,length},iron);
            for(float side : {-1.f,1.f})
                rail.panel({side*.155f,.01f,0},{.05f,.092f,length},steel);
            for(int i=0;i<2;++i)
                rail.stock({x*(.364f+i*.14f),.054f,0},i?.074f:.132f,length,i?brass:steel,Axis::Z);
            for(int j=-3;j<=3;++j){
                rail.panel({x*.233f,.084f,j*1.78f},{.73f,.218f,.07f},iron);
                rail.panel({x*.485f,.186f,j*1.78f},{.07f,.31f,.07f},steel);
            }
        }
        const float back[2][4]={{-6.15f,-3.65f,-1.15f,6.35f},{-3.1f,-.3f,2.5f,8.9f}};
        for(float x : back[second]){
            Assembly wall{s,{x,
                             0,second?-33.35f:-7.94f}};
            for(float y : {1.35f,3.36f})
                wall.panel({0,y,0},{second?2.61f:2.25f,.018f,.019f},iron);
            for(float side : {-1.f,1.f})
                for(float y : {1.46f,3.25f})
                    wall.stock({side*(second?1.16f:.998f),y,.004f},.041f,.018f,steel,Axis::Z);
        }
    }
}
