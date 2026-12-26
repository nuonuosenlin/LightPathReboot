#include "scene.hpp"
#include <algorithm>
#include <cmath>

namespace {
using glm::vec3;
constexpr vec3 rubber(.014f,.021f,.028f),slate(.062f,.092f,.122f),steel(.32f,.41f,.47f);
constexpr vec3 ivory(.57f,.62f,.63f),zinc(.25f,.30f,.33f),ice(.27f,.84f,.92f);
constexpr vec3 brass(.72f,.35f,.082f),warm(1.f,.83f,.57f);

struct Shell {
    Scene& s;
    void block(vec3 p,vec3 size,vec3 color,float finish=0,Material mat=Material::Plain){
        bool alloy=color==steel || color==brass;
        if(mat==Material::Plain) mat=finish<0?Material::Epoxy:color==brass?Material::Copper:
            color==steel?Material::Aluminium:color==rubber?Material::Rubber:
            color==zinc?Material::Steel:Material::Coating;
        s.structure.push_back({{p,alloy?.72f:.06f},{size,alloy?.34f:.63f},{color,finish},float(mat)});
    }

    // Keep the ray and collision plane at y=0. The backing tray is visible
    // through the clearance between individual 24 mm raised-floor panels.
    void deck(Box& base){
        base.mesh=Mesh::Hidden;
        vec3 span=base.size;
        int nx=int(std::round(span.x/1.36f)),nz=int(std::round(span.z/1.36f));
        if(base.center.z<-9 && base.center.z>-20){nx=3;nz=6;}
        float dx=span.x/nx,dz=span.z/nz;
        for(int i=0;i<nx;i++) for(int j=0;j<nz;j++){
            float x=base.center.x+(i+.5f-.5f*nx)*dx;
            float z=base.center.z+(j+.5f-.5f*nz)*dz;
            block({x,-.012f,z},{dx-.011f,.024f,dz-.011f},base.color,-1);
        }
        block(base.center-vec3(0,.012f,0),span-vec3(0,.024f,0),rubber);
    }

    void threshold(float x,float z,float width){
        block({x,.002f,z},{width,.005f,.45f},steel,0,Material::Tread);
        for(float sign:{-1.f,1.f}){
            block({x,.005f,z+sign*.138f},{width,.003f,.043f},rubber);
            block({x,.007f,z+sign*.14f},{width,.003f,.012f},zinc);
            for(int i=0;i<3;i++) block({x+sign*(width*.5f-.085f-i*.08f),.006f,z},{.038f,.004f,.17f},slate);
        }
    }

    void hatch(float x,float z,const lab::DoorState& door){
        threshold(x,z,2.72f);
        vec3 status=door.unlocked?ice:warm;
        // Return the recessed header down to the top of the sliding panels.
        block({x,3.097f,z-.012f},{2.81f,.326f,.27f},slate);
        block({x,3.045f,z+.31f},{2.76f,.11f,.49f},rubber);
        block({x,2.99f,z+.55f},{2.76f,.046f,.08f},steel);
        block({x,3.115f,z+.615f},{.54f,.14f,.115f},slate);
        block({x,3.115f,z+.678f},{.28f,.058f,.024f},rubber);
        block({x,3.115f,z+.694f},{.064f,.033f,.012f},status,1.28f);
        for(float sign:{-1.f,1.f}){
            float post=x+sign*1.47f;
            block({post,1.55f,z+.555f},{.21f,3.04f,.025f},slate);
            block({post-sign*.082f,1.55f,z+.582f},{.033f,3.04f,.053f},steel);
            for(float y:{.18f,2.90f}){
                block({post,y,z+.599f},{.23f,.25f,.07f},zinc);
                for(float k:{-.067f,.067f}) block({post+k,y,z+.642f},{.025f,.025f,.02f},rubber);
            }
            block({x+sign*1.355f,1.48f,z+.36f},{.032f,2.96f,.33f},rubber);
            // The seal, pressure ribs and lock travel with the physical sliding leaf.
            float leaf=x+sign*(.68f+1.38f*door.travel());
            auto trim=[&](vec3 pos,vec3 size,vec3 color,float glow=0){
                float left=std::max(x-1.36f,pos.x-size.x*.5f);
                float right=std::min(x+1.36f,pos.x+size.x*.5f);
                if(right-left<.0005f) return;
                pos.x=(left+right)*.5f;
                size.x=right-left;
                block(pos,size,color,glow);
            };
            trim({leaf-sign*.655f,1.47f,z+.125f},{.044f,2.92f,.029f},rubber);
            trim({leaf-sign*.587f,1.47f,z+.143f},{.049f,2.75f,.014f},steel);
            for(float y:{.32f,2.29f}){
                trim({leaf,y,z+.143f},{1.16f,.025f,.015f},slate);
                trim({leaf,y-.036f,z+.146f},{1.16f,.023f,.022f},steel);
            }
            trim({leaf-sign*.45f,1.32f,z+.147f},{.17f,.56f,.023f},slate);
            trim({leaf-sign*.45f,1.32f,z+.162f},{.086f,.35f,.01f},rubber);
            trim({leaf-sign*.45f,1.52f,z+.162f},{.069f,.031f,.012f},status,.72f);
            for(int i=0;i<4;++i)
                trim({leaf+sign*.17f,2.46f+i*.061f,z+.145f},{.66f,.021f,.02f},slate);
        }
        block({x+1.61f,1.38f,z+.54f},{.21f,.46f,.19f},slate);
        block({x+1.61f,1.44f,z+.64f},{.146f,.18f,.025f},rubber);
        block({x+1.61f,1.46f,z+.656f},{.096f,.03f,.014f},status,1.28f);
    }

    // Gaskets and separate pressure caps clamp the inner and outer panes.
    void facade(float pane,float face,float first,float step,int count,float height,float dir){
        float mid=first+.5f*step*count,length=std::abs(step)*count;
        Box outer{{pane-dir*.146f,height*.5f,mid},{.016f,height,length},{.135f,.21f,.32f}};
        outer.material=Material::Glazing;
        outer.opacity=.028f;
        outer.roughness=.08f;
        outer.blocksMovement=false;
        s.details.push_back(outer);
        for(int i=0;i<=count;i++){
            float z=first+i*step;
            block({pane-dir*.109f,height*.5f,z},{.132f,height,.092f},slate);
            for(float side:{-1.f,1.f})
                block({pane+dir*.056f,height*.5f,z+side*.082f},{.074f,height,.029f},rubber);
            for(float y:{.42f,height-.53f}){
                block({face,y,z},{.082f,.235f,.174f},steel);
                for(float dy:{-.066f,.066f}) block({face+dir*.049f,y+dy,z},{.022f,.024f,.024f},rubber);
            }
        }
        for(float y:{.315f,height-.32f}){
            block({pane-dir*.063f,y,mid},{.16f,.053f,length},rubber);
            block({face,y,mid},{.045f,.047f,length},steel);
        }
    }

    void bridge(){
        for(float side:{-1.f,1.f}){
            float x=3.2f+side*2;
            facade(x,x-side*.202f,-8.65f,-2,6,4,-side);
            for(int j=0;j<6;++j){
                float z=-9.65f-j*2;
                block({x-side*.08f,3.83f,z},{.34f,.19f,1.76f},slate);
                for(float k:{-1.f,1.f}){
                    block({x-side*.19f,.955f,z+.82f*k},{.113f,.195f,.075f},steel);
                    block({x-side*.28f,3.67f,z+.88f*k},{.252f,.24f,.076f},zinc);
                    block({x-side*.08f,2.06f,z+.876f*k},{.028f,.052f,.084f},ivory);
                }
                block({x-side*.38f,.006f,z},{.215f,.014f,1.96f},slate);
                block({x-side*.268f,.013f,z},{.021f,.017f,1.98f},steel);
            }
        }
        threshold(4.09f,lab::filterEntranceZ,1.41f);
        for(float x:{1.82f,3.14f})
            block({x,1.7f,-20.52f},{.039f,1.38f,.067f},steel);
        block({4.09f,2.47f,-20.53f},{1.4f,.055f,.105f},rubber);
        for(float x:{3.37f,4.8f})
            block({x,1.23f,-20.5f},{.054f,2.46f,.063f},steel);
    }
    // Sheet-metal wall cassettes with a recessed service seam and a removable cover.
    void wall(float left,float right,float z,float height,int bays,float dir,vec3 color){
        float pitch=(right-left)/bays;
        for(int i=0;i<bays;i++){
            float x=left+pitch*(i+.5f);
            auto face=[&](float dx,float y,float d,float w,float h,float t,vec3 tint){
                block({x+dx,y,z+dir*d},{w,h,t},tint,0,tint==color?Material::Plaster:Material::Plain);
            };
            float mid=height*.61f;
            face(0,mid,.04f,pitch-.036f,height*.62f,.085f,color);
            face(0,.15f*height+.065f,.056f,pitch-.038f,height*.3f-.19f,.114f,color*.73f);
            face(0,.3f*height,.046f,pitch-.014f,.042f,.03f,rubber);
            face(0,.3f*height+.053f,.092f,pitch-.035f,.038f,.042f,steel);
            face(0,height*.96f,.068f,pitch-.027f,height*.066f,.14f,slate);
            if(i%3==1){
                float y=height*.71f;
                face(0,y,.098f,1.08f,.67f,.04f,rubber);
                face(0,y,.124f,1.046f,.632f,.02f,zinc);
                for(int j=-3;j<=3;j++)
                    face(0,y+j*.066f,.139f,.82f,.026f,.018f,slate);
                for(float side:{-1.f,1.f}) for(float v:{-.257f,.257f})
                    face(.468f*side,y+v,.145f,.03f,.03f,.023f,steel);
            }
        }
        block({.5f*(left+right),.07f,z+dir*.08f},{right-left,.14f,.17f},slate);
        block({.5f*(left+right),.146f,z+dir*.16f},{right-left,.023f,.045f},steel);
    }

    // Suspended trays, alternating return vents and linear diffuser housings.
    void ceiling(float center,float z0,float z1,float top,int rows,vec3 paint){
        float span=(z1-z0)/rows;
        for(int i=0;i<rows;i++){
            float z=z0+(i+.5f)*span;
            for(int j=-3;j<=3;j++){
                float x=center+j*2.16f;
                block({x,top-.055f,z},{2.12f,.102f,span-.047f},paint,0,Material::Plaster);
                if((j==-2 || j==2) && i%3==1){
                    block({x,top-.125f,z},{1.29f,.046f,.84f},slate);
                    for(int k=-5;k<=5;k++)
                        block({x,top-.161f,z+.066f*k},{1.19f,.036f,.029f},zinc);
                }
            }
        }
        for(float sign:{-1.f,1.f}){
            float x=center+sign*6.48f,z=(z1+z0)/2;
            block({x,top-.138f,z},{.415f,.126f,z1-z0},slate);
            for(int i=0;i<rows;i++){
                float pos=z0+(i+.5f)*span;
                block({x,top-.215f,pos},{.285f,.032f,span-.22f},paint,.56f);
            }
        }
    }

    void labRoom(){
        facade(-7.94f,-7.622f,-8.04f,2.68f,6,5,1);
        wall(-7.72f,7.78f,8.10f,5,7,-1,ivory);
        ceiling(0,-8.03f,8.05f,5,8,zinc);
        for(int i=-2;i<=2;i++){
            float z=i*3.2f;
            block({7.729f,1.08f,z},{.061f,.81f,2.91f},zinc);
            block({7.712f,1.54f,z},{.10f,.053f,2.93f},steel);
            block({7.773f,.46f,z},{.16f,.135f,3.16f},slate);
            for(float y:{.82f,3.54f}) for(float sign:{-1.f,1.f})
                block({7.678f,y,z+sign*1.302f},{.05f,.065f,.065f},steel);
            if(i%2==0){
                block({7.714f,2.45f,z},{.094f,1.15f,1.44f},rubber);
                block({7.65f,2.45f,z},{.06f,1.095f,1.386f},zinc);
                block({7.612f,2.45f,z+.56f},{.021f,.29f,.044f},slate);
                for(int j=0;j<6;++j) block({7.61f,2.11f+j*.058f,z},{.035f,.026f,.84f},slate);
            }
        }
        for(float x:{-6.15f,-3.65f,-1.15f,6.35f}){
            block({x,.234f,-8.022f},{2.38f,.16f,.159f},rubber);
            block({x,3.59f,-7.902f},{1.65f,.018f,.026f},steel);
            for(float d:{-1.f,1.f}) for(float y:{.53f,4.226f})
                block({x+d*.966f,y,-7.928f},{.052f,.052f,.038f},steel);
        }
        for(float side:{-1.f,1.f}){
            block({side*3.8f,4.858f,0},{.335f,.262f,11.88f},slate);
            for(int j=-3;j<=3;j++)
                block({side*3.8f,4.672f,1.63f*j},{.263f,.019f,.063f},steel);
        }
    }

    void gallery(){
        facade(-4.76f,-4.585f,-20.65f,-2.18f,6,4.8f,1);
        wall(-4.53f,1.58f,-20.77f,4.76f,3,-1,ivory);
        wall(4.83f,11.07f,-20.77f,4.76f,3,-1,ivory);
        ceiling(3.2f,-33.45f,-20.8f,4.8f,7,ivory);
        for(float x:{-2.45f,2.56f,7.75f}) for(int i=0;i<3;++i){
            float z=-22.82f-i*4.08f;
            for(float side:{-1.f,1.f}){
                block({x+side*.92f,4.59f,z},{.039f,.32f,1.22f},steel);
                block({x+side*1.07f,4.268f,z},{.09f,.085f,1.46f},zinc);
            }
        }
        for(float x:{-.3f,2.5f,8.9f,-3.1f}){
            block({x,.176f,-33.338f},{2.67f,.24f,.11f},slate);
            for(float side:{-1.f,1.f})
                block({x+side*1.19f,2.38f,-33.33f},{.032f,3.86f,.062f},steel);
        }
    }

    void absorption(){
        wall(-4.2f,3.81f,-35.86f,5.34f,4,-1,slate);
        wall(6.88f,11.06f,-35.86f,5.34f,2,-1,slate);
        for(int j=0;j<6;++j){
            float z=-37.115f-2.53f*j;
            for(int k=0;k<7;k++){
                float x=-3.31f+2.16f*k;
                block({x,5.318f,z},{2.125f,.153f,2.29f},rubber);
                for(float dx:{-.72f,0.f,.72f})
                    block({x+dx,5.21f,z},{.074f,.075f,2.29f},slate);
            }
            block({10.806f,.36f,z},{.127f,.27f,2.465f},slate);
            for(int i=0;i<4;i++)
                block({10.817f,3.97f+i*.132f,z},{.103f,.068f,2.19f},rubber);
        }
    }

    void plant(){
        wall(-4.04f,-.82f,-53.71f,9.7f,2,-1,slate);
        wall(2.23f,10.42f,-53.71f,9.7f,4,-1,slate);
        for(int i=-3;i<=3;++i){
            float x=3.2f+i*2.17f;
            block({x,9.394f,-61.7f},{.56f,.105f,15.83f},zinc);
            for(float dz:{-5.f,-2.5f,0.f,2.5f,5.f}){
                block({x,9.28f,-61.7f+dz},{.645f,.14f,.27f},slate);
                for(float dx:{-.21f,.21f}) block({x+dx,9.184f,-61.7f+dz},{.071f,.069f,.071f},brass);
            }
        }
        for(float side:{-1.f,1.f}){
            float x=3.2f+side*6.47f;
            for(float dx:{-.24f,.24f})
                block({x+dx,.032f,-61.99f},{.06f,.071f,11.96f},zinc);
            for(int i=0;i<12;i++){
                float z=-56.53f-.99f*i;
                block({x,.077f,z},{.54f,.038f,.081f},steel,0,Material::Tread);
                block({x,.10f,z},{.25f,.009f,.081f},brass);
            }
        }
    }
};
} // namespace

void lab::buildStructure(Scene& s,const Setup& setup){
    Shell shell{s};
    s.structure.reserve(2400);
    for(auto& b:s.boxes) if(b.tiled) shell.deck(b);
    shell.labRoom();
    shell.bridge();
    shell.gallery();
    shell.hatch(exitX,-8.30f,setup.reflectionDoor);
    shell.hatch(finalExitX,finalExitZ,setup.filterDoor);
    if(setup.filterDoor.unlocked){
        shell.absorption();
        shell.hatch(prismExitX,prismExitZ,setup.prismDoor);
    }
    if(setup.prismDoor.unlocked) shell.plant();
}
