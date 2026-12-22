#include "hud.hpp"
#include "spectrum_panel.hpp"
#include <glad/gl.h>
#include <stb_image.h>
#include <glm/geometric.hpp>
#include <algorithm>
#include <cmath>
#include <fstream>
#include <stdexcept>
#include <unordered_map>
#include "hud_glyphs.inc"

unsigned hudProgram(const char*,const char*);
namespace {
using namespace glm;
using std::wstring;
using std::to_wstring;
constexpr vec4 ink{.94,.97,1,1},dim{.68,.78,.85,1},ice{.34,.93,1,1},gold{1,.76,.37,1},
    green{.44,1,.72,1},base{.025,.063,.105,.92},line{.19,.29,.36,1};
constexpr vec4 rgb[]={{1,.46,.38,1},green,{.42,.72,1,1}};
constexpr const wchar_t* rooms[]={L"反射实验室",L"高空连廊",L"滤光分析室",L"光谱迷阵",L"核心能源室"};
constexpr const wchar_t* devices[]={L"出口",L"反射镜",L"一号镜",L"二号镜",L"滤片架",L"分光棱镜",L"狭缝挡板",L"导光棱镜",
    L"红路前镜",L"红路后镜",L"绿路分光棱镜",L"绿路狭缝",L"绿路导光棱镜",L"蓝路反射镜",L"蓝路滤片架",L"功率控制台"};
int indexOf(wchar_t c){
    static const auto indices=[](){
        std::unordered_map<wchar_t,int> map;
        for(int i=0;glyphs[i];++i) map.emplace(glyphs[i],i);
        return map;
    }();
    auto it=indices.find(c);
    return it==indices.end()?'?'-32:it->second;
}
wstring value(float v,bool mm=false){
    int t=int(std::round(v*10));
    return mm?to_wstring(int(std::round(v)))+L" mm":
        (t<0?L"-":L"")+to_wstring(std::abs(t)/10)+L"."+to_wstring(std::abs(t)%10)+L"°";
}
wstring band(const Spectrum& s){
    return s.selectedMin?to_wstring(s.selectedMin)+L"–"+to_wstring(s.selectedMax)+L" nm":L"无透射光";
}
}

Hud::Hud(const std::filesystem::path& assets){
    std::ifstream stream(assets/"hud.png",std::ios::binary);
    std::vector<unsigned char> bytes((std::istreambuf_iterator<char>(stream)),{});
    int x,y;
    stbi_set_flip_vertically_on_load(false);
    auto pixels=stbi_load_from_memory(bytes.data(),int(bytes.size()),&x,&y,nullptr,1);
    if(!pixels) throw std::runtime_error("Missing assets/hud.png");
    glGenTextures(1,&atlas);
    glBindTexture(GL_TEXTURE_2D,atlas);
    glTexImage2D(GL_TEXTURE_2D,0,GL_R8,x,y,0,GL_RED,GL_UNSIGNED_BYTE,pixels);
    stbi_image_free(pixels);
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
    glBindTexture(GL_TEXTURE_2D,0);
    program=hudProgram(R"(#version 330 core
layout(location=0) in vec2 pos;
layout(location=1) in vec2 coord;
layout(location=2) in vec4 color;
uniform vec2 size;
out vec4 tint;
out vec2 uv;
void main(){
    gl_Position=vec4((pos/size-.5)*vec2(2,-2),0,1);
    tint=color; uv=coord;
})",R"(#version 330 core
in vec4 tint;
in vec2 uv;
out vec4 frag;
uniform sampler2D sheet;
void main(){
    float coverage=smoothstep(.106,.79,texture(sheet,uv).r);
    frag=vec4(tint.rgb,tint.a*(uv.x<0.?1.:coverage));
})");
    glGenVertexArrays(1,&vao);
    glGenBuffers(1,&buffer);
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER,buffer);
    for(int i=0;i<3;++i){
        glEnableVertexAttribArray(i);
        glVertexAttribPointer(i,i==2?4:2,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<void*>(i*sizeof(vec2)));
    }
    glBindVertexArray(0);
}
Hud::~Hud(){
    glDeleteTextures(1,&atlas);
    glDeleteBuffers(1,&buffer);
    glDeleteVertexArrays(1,&vao);
    glDeleteProgram(program);
}
void Hud::rect(float x,float y,float a,float b,Color c,int glyph){
    if(a<=0 || b<=0) return;
    float u=glyph<0?-1:glyph%32/32.f,v=glyph/32/32.f,d=1.f/32;
    Vertex p[]={{ {x,y},{u,v},c },{{x+a,y},{u+d,v},c},{{x+a,y+b},{u+d,v+d},c},{{x,y+b},{u,v+d},c}};
    for(int i:{0,1,2,0,2,3}) vertices.push_back(p[i]);
}
float Hud::width(const Text& str,float size){
    float v=0;
    for(auto c:str) v+=advances[indexOf(c)]*size/44;
    return v;
}
void Hud::text(float x,float y,const Text& str,float size,Color c,float align){
    x-=align*width(str,size);
    for(auto ch:str){
        int i=indexOf(ch);
        float d=size*64/44,a=advances[i]*size/44;
        if(ch!=' ') rect(x+(a-d)/2,y-d/2,d,d,c,i);
        x+=a;
    }
}
void Hud::panel(float x,float y,float a,float b){
    rect(x,y,a,b,base);
    rect(x,y,a,1,{.67,.91,1,.37});
    rect(x,y,3,32,ice);
}
void Hud::key(float x,float y,const Text& k){
    float a=std::max(25.f,width(k,14)+14);
    rect(x,y-12,a,24,{.16,.28,.36,1});
    text(x+a/2,y,k,14,ink,.5f);
}

void Hud::target(const Interface& ui,Control next){
    if(!ui.guide || ui.overview || ui.tuning || ui.active!=Control::None ||
       ui.focus!=Control::None || ui.s.reboot>=1 || ui.s.playerInBeam || ui.s.white()) return;
    vec3 point;
    if(next==Control::None){
        if(ui.room==Area::Core) return;
        point=ui.room==Area::Reflection?vec3(lab::exitX,1.5f,-8.36f):
              ui.room==Area::Observation?vec3(lab::exitX,1.5f,lab::filterEntranceZ):
              ui.room==Area::Filter?vec3(lab::finalExitX,1.5f,lab::finalExitZ):vec3(lab::prismExitX,1.5f,lab::prismExitZ);
    }else{
        vec3 sum(0);
        int n=0;
        for(auto& b:ui.s.boxes) if(b.control==next){sum+=b.center;++n;}
        if(!n) return;
        point=sum/float(n);
    }
    vec3 delta=point-ui.eye;
    vec3 right=normalize(cross(ui.forward,vec3(0,1,0)));
    float f=dot(delta,ui.forward),dx=dot(delta,right),dy=dot(delta,cross(right,ui.forward));
    float k=h*.9813f/std::max(.1f,f);
    float x=w/2+dx*k,y=h/2-dy*k;
    bool side=f<=0 || x<90 || x>w-90;
    if(side) x=dx<0?94:w-94;
    y=side?h*.5f:std::clamp(y-52,h*.38f,h*.66f);
    if(std::abs(x-w/2)<90 && std::abs(y-h/2)<33) y=h/2-58;
    Text name=devices[int(next)];
    if(side) name=dx<0?L"‹  "+name:name+L"  ›";
    else if(fabs(dy*k)>h*.30f) name+=dy>0?L"  ↑":L"  ↓";
    float a=width(name,15)+28;
    rect(x-a/2,y-15,a,30,base);
    text(x,y,name,15,ice,.5f);
    if(!side){
        rect(x-11,y+14,22,2,ice);
        rect(x-2,y+20,4,4,ice);
    }
}
void Hud::task(const Interface& ui){
    auto& s=ui.s;
    bool core=ui.room==Area::Core,prism=ui.room==Area::Prism,working=ui.active!=Control::None;
    int room=int(ui.room),id=std::max(1,room);
    Text goal;
    Control next=Control::None;
    if(s.reboot>=1) goal=L"实验室已重启   ·   F9 重播结尾";
    else if(ui.room==Area::Observation) goal=L"沿连廊前进，穿过 02 号门";
    else if(ui.open && !core) goal=L"接收器已激活，沿青色灯带前往出口";
    else if(ui.room==Area::Reflection){
        next=Control::Mirror;
        goal=working?L"转动镜面，让反射光照进接收器":L"靠近镜台，将准星对准反射镜";
        if(s.receiverActive) goal=L"光束已对准，松开鼠标锁定";
    }else if(ui.room==Area::Filter){
        next=s.filterSpot?Control::Filter:s.relayHit?Control::FilterMirror:Control::Relay;
        goal=s.filterReceiverActive?L"光路已对准，松开鼠标锁定":
             s.filterSpot?L"组合滤片，使透射光呈琥珀色":
             s.relayHit?L"调节二号镜，让白光穿过滤片架":L"转动一号镜，让白光照向二号镜";
    }else if(prism){
        next=!s.split()?Control::Prism:!s.selected()?Control::Slit:Control::Guide;
        goal=s.prismActive()?L"光束已到达，松开鼠标锁定":
            !s.split()?L"旋转三棱镜，展开完整光谱":
            !s.selected()?L"移动狭缝，截取 540 nm 附近的绿光":
            s.guideEntered && s.guideIncidence<=s.criticalAngle?L"发生漏光，增大内部入射角":
            s.guidedHits>=5?L"已全反射，微调方向对准墙后接收器":L"转动导光棱镜，让绿光绕过障碍";
    }else{
        const auto& g=s.green;
        next=!s.mix.r?(s.redRelay?Control::Red:Control::RedRelay):
             !g.split()?Control::GreenPrism:!g.selected()?Control::GreenSlit:
             g.receivedHits<6?Control::Green:!s.blueArrived?Control::Blue:
             !s.mix.b?Control::BlueFilter:Control::Console;
        goal=s.charge>=1?L"白光已锁定，正在重启":s.white()?L"保持白光稳定两秒":
            next==Control::Console?L"瞄准控制台，将三路输出调至约 100":
            next==Control::GreenSlit?L"移动绿路狭缝，选取 540 nm 绿光":
            next==Control::GreenPrism?L"转动绿路棱镜，展开光谱":
            next==Control::Green?L"微调导光方向和狭缝，让绿光入射":
            next==Control::BlueFilter?L"叠加滤片，仅保留蓝光":
            next==Control::Blue?L"转动蓝路反射镜，对准中央核心":
            s.redRelay?L"转动前镜，将红光反射至核心":L"先用后镜将红光反射至前镜";
    }
    if(working && core && s.charge<1 && !s.white() && next!=ui.active){
        if(ui.active==Control::Blue) goal=s.blueArrived?L"蓝路已对准，按 E 返回":L"将光束反射至中央核心";
        if(ui.active==Control::GreenSlit) goal=L"调整绿路狭缝，选取 540 nm 绿光";
        if(ui.active==Control::GreenPrism) goal=L"旋转绿路棱镜，展开完整光谱";
        if(ui.active==Control::Green) goal=L"微调绿路导光棱镜，对准核心";
        if(ui.active==Control::RedRelay) goal=L"后镜将红光反射到前镜";
        if(ui.active==Control::Red) goal=L"前镜将红光反射到核心";
    }
    bool blocked=s.playerInBeam && !ui.open && s.charge<1;
    if(blocked) goal=working?L"身体挡光，按 E 退出后移开":L"身体挡光，向侧面移动一步";
    if(ui.blocker) goal=L"测试挡板已放置，按 F2 移除";
    target(ui,next);
    float extra=core?99:prism?(s.guideEntered?115:86):room==0?36:0;
    panel(24,24,352,96+extra);
    text(43,51,L"0"+to_wstring(id),22,ice);
    text(84,51,rooms[room],20,ink);
    for(int i=0;i<4;++i) rect(267+23*i,49,18,4,s.reboot>=1 || i<id-1?green:i==id-1?ice:line);
    text(43,91,goal,16,blocked?gold:ink);
    if(room==0){
        text(43,129,working?L"入射角 = 反射角   "+value(s.incidenceAngle):L"接收器对准度",14,dim);
        float x=working?231:155;
        rect(x,126,354-x,6,line);
        rect(x,126,(354-x)*(s.receiverActive?1:s.alignment),6,s.receiverActive?green:ice);
    }
    if(prism){
        for(int i=0;i<156;++i){
            auto color=lab::spectralColor(380+400.f*i/155);
            rect(43+2*i,116,2.1f,7,{glm::sqrt(color),1});
        }
        if(s.selectedMin) rect(41+(s.selectedMin+s.selectedMax-760)*.39f,112,4,15,ink);
        text(43,144,L"选光   "+band(s),15,s.selected()?green:dim);
        text(355,144,L"目标   540 nm",14,green,1);
        if(s.guideEntered) text(43,207,L"入射角  "+value(s.guideIncidence)+L"      临界角  "+value(s.criticalAngle),15,ink);
        {
            const wchar_t* names[]={L"分光",L"选光",L"导光",L"接收"};
            bool done[]={s.split(),s.selected(),s.guidedHits>=5,s.prismActive()};
            for(int i=0;i<4;++i){
                rect(43+82*i,175,7,7,done[i]?green:line);
                text(58+82*i,178,names[i],14,done[i]?green:dim);
            }
        }
    }
    if(core){
        const wchar_t* names[]={L"红路",L"绿路",L"蓝路"};
        const wchar_t* status[]={s.redRelay?L"调节前镜":L"调节后镜",
            !s.green.split()?L"等待分光":!s.green.selected()?L"等待选光":L"等待导光",
            s.blueArrived?L"等待滤光":L"等待反射"};
        for(int i=0;i<3;++i){
            float y=125+i*29;
            text(43,y,names[i],15,rgb[i]);
            for(int j=0;j<5;++j) rect(99+22*j,y-4,17,8,j<s.power[i]?rgb[i]:line);
            Text state=s.mix[i]>0?L"输出  "+to_wstring(int(std::round(s.mix[i]*100/.81f))):Text(status[i]);
            if(i==1 && ui.active==Control::GreenSlit) state=band(s.green);
            text(355,y,state,15,s.mix[i]>0?rgb[i]:dim,1);
        }
        rect(43,204,312,3,line);
        rect(43,204,s.charge*312,3,green);
    }
}

void Hud::dial(const Interface& ui){
    auto c=ui.active;
    auto d=lab::dial(c);
    bool mm=c==Control::Slit || c==Control::GreenSlit;
    auto accent=mm?gold:ice;
    float v=ui.optics[c],x=w/2-320,y=h-169;
    panel(x,y,640,145);
    text(x+22,y+27,devices[int(c)],18,ink);
    text(x+320,y+27,value(v,mm),21,accent,.5f);
    text(x+618,y+27,ui.snapped?L"刻度已吸附":L"滚轮微调   "+value(d.fine,mm),15,dim,1);
    auto pos=[&](float n){return x+23+594*(n-d.low)/(d.high-d.low);};
    for(float a=std::ceil(d.low/d.tick)*d.tick;a<=d.high;a+=d.tick){
        bool major=std::abs(std::remainder(a,d.tick*(mm?5:2)))<.01f;
        rect(pos(a),y+(major?48:54),2,major?16:10,dim);
    }
    rect(x+23,y+64,594,3,line);
    rect(x+23,y+64,pos(v)-x-23,3,accent);
    rect(pos(v)-2,y+44,4,29,accent);
    text(x+22,y+84,to_wstring(int(d.low)),13,dim);
    text(x+618,y+84,to_wstring(int(d.high)),13,dim,1);
    text(x+22,y+118,L"按住左键横拖",16,ink);
    key(x+176,y+118,L"X"); text(x+212,y+118,L"复位",16,dim);
    key(x+285,y+118,L"Tab"); text(x+337,y+118,L"按住看原视角",16,dim);
    key(x+508,y+118,L"E"); text(x+545,y+118,L"完成",16,accent);
}
void Hud::filters(const Interface& ui){
    bool blue=ui.room==Area::Core;
    auto live=lab::transmission(ui.rack);
    bool hit=blue?ui.s.blueArrived:bool(ui.s.filterSpot);
    bool match=blue?ui.s.mix.b>0:ui.s.filterReceiverActive;
    float s=SpectrumPanel::scale(int(std::round(w*scale)),int(std::round(h*scale)))*.86f/scale;
    float x=w-305*s,y=(h-350*s)/2;
    panel(x,y,284*s,350*s);
    text(x+267*s,y+23*s,L"透光率  "+to_wstring(int(std::round(100*(live.r+live.g+live.b)/3)))+L"%",13*s,dim,1);
    text(x+17*s,y+23*s,blue?L"蓝路滤片架":L"琥珀滤片架",17*s,ice);
    text(x+17*s,y+61*s,L"目标",13*s,dim);
    rect(x+59*s,y+51*s,66*s,21*s,{blue?lab::transmission(lab::bluePair):lab::amberTarget,1});
    text(x+145*s,y+61*s,L"透射",13*s,dim);
    rect(x+188*s,y+51*s,78*s,21*s,{live,1});
    const wchar_t* names[]={L"金黄",L"青蓝",L"玫红",L"紫罗兰",L"烟灰"};
    for(int i=0;i<5;++i){
        float top=y+(90+i*36)*s;
        bool on=ui.rack&(1<<i);
        rect(x+16*s,top,252*s,31*s,ui.hover==i?line:on?Color(.06,.26,.3,1):Color(.08,.14,.21,1));
        rect(x+24*s,top+7*s,18*s,17*s,{lab::plates[i].pass,1});
        text(x+54*s,top+15*s,to_wstring(i+1)+L"    "+names[i],14*s,ink);
        text(x+255*s,top+15*s,on?L"已装入":L"装入",13*s,on?green:dim,1);
    }
    rect(x+18*s,y+275*s,248*s,3*s,line);
    rect(x+18*s,y+275*s,248*s*(live.r+live.g+live.b)/3,3*s,ice);
    Text status=ui.s.playerInBeam?L"身体挡光，按 E 退出后移开":match?L"接收器已匹配":!hit?L"未命中接收器，请检查反射镜":
        (blue?live.b<.55f:live.r<.94f)?L"能量不足，请取下部分滤片":L"颜色未匹配，点击或按 1–5 装卸";
    text(x+18*s,y+298*s,status,13*s,match?green:gold);
    text(x+18*s,y+328*s,L"C   清空滤片           E   完成",13*s,ink);
}

void Hud::manual(const Interface& ui){
    rect(0,0,w,h,{.01,.03,.06,.53});
    float x=w/2-325,y=h/2-218;
    panel(x,y,650,436);
    text(x+32,y+41,L"操作手册",25,ink);
    text(x+618,y+41,L"松开 F1 返回",15,ice,1);
    rect(x+32,y+75,586,1,line);
    const wchar_t* keys[]={L"W A S D",L"E",L"鼠标",L"Tab",L"H",L"M   −   +",L"R"};
    const wchar_t* help[]={L"移动，左键控制视角，Esc 释放鼠标",L"靠近并瞄准设备，进入或结束调节",
        L"横拖粗调，滚轮微调，X 复位当前设备",L"调节时看原视角，第三、四关可按住俯视",
        L"显示或隐藏下一台设备的方向标记",L"静音或调节游戏音量",L"从本次启动的关卡重新开始"};
    for(int i=0;i<7;++i){
        key(x+32,y+105+i*37,keys[i]);
        text(x+157,y+105+i*37,help[i],16,ink);
    }
    const wchar_t* tips[]={L"琥珀色虚线是法线，入射角和反射角相等。",L"沿连廊的灯带走到另一端，从门洞进入分析室。",
        L"滤片会削弱光线。先对准两面镜子，再叠加滤片。",L"从玻璃射向空气时，入射角大于临界角才会全反射。",
        L"瞄准控制台按 1 红转绿、2 绿转蓝、3 蓝转红。"};
    rect(x+32,y+365,586,1,line);
    text(x+32,y+398,tips[int(ui.room)],17,gold);
}

void Hud::draw(int widthPx,int heightPx,const Interface& ui){
    vertices.clear();
    scale=std::min(widthPx/1060.f,heightPx/720.f);
    w=widthPx/scale; h=heightPx/scale;
    if(ui.help) manual(ui);
    else{
        if(!ui.tuning) task(ui);
        float x=w-239;
        rect(x,24,215,42,base);
        key(x+10,45,L"F1"); text(x+52,45,L"按住查阅",14,ink);
        key(x+128,45,L"H"); text(x+161,45,ui.guide?L"定位开":L"定位关",13,ui.guide?ice:dim);
        if(ui.volume!=8){
            rect(w-171,72,147,32,base);
            text(w-98,88,ui.volume<0?L"音频不可用":ui.volume==0?L"M  已静音":L"音量  "+to_wstring(ui.volume*10)+L"%",14,dim,.5f);
        }
        if(ui.tuning) filters(ui);
        else if(ui.active!=Control::None) dial(ui);
        else if(!ui.overview){
            bool aim=ui.focus!=Control::None && !(ui.focus>=Control::Red && ui.s.charge>=1);
            if(aim){
                Text prompt=ui.focus==Control::Console?L"1  红转绿      2  绿转蓝      3  蓝转红":L"E    调节"+Text(devices[int(ui.focus)]);
                float a=width(prompt,17)+38;
                rect((w-a)/2,h/2+34,a,40,base);
                text(w/2,h/2+54,prompt,17,ice,.5f);
            }
            if(!ui.looking || !ui.record){
                Text help=!ui.looking?L"点击左键控制视角     ·     WASD 移动":
                  ui.room==Area::Core || ui.room==Area::Prism?L"按住 Tab 俯视光路     ·     E 操作设备":L"瞄准设备按 E 操作     ·     Esc 释放鼠标";
                float a=width(help,15)+42;
                rect((w-a)/2,h-52,a,35,base);
                text(w/2,h-35,help,15,ink,.5f);
            }
            for(int i:{-1,1}){
                rect(w/2+(i<0?-11:3),h/2-2,8,4,base);
                rect(w/2-2,h/2+(i<0?-11:3),4,8,base);
                rect(w/2+(i<0?-10:4),h/2-1,6,2,aim?ice:ink);
                rect(w/2-1,h/2+(i<0?-10:4),2,6,aim?ice:ink);
            }
            rect(w/2-2,h/2-2,4,4,base);
            rect(w/2-1,h/2-1,2,2,aim?ice:ink);
        }
    }
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D,atlas);
    glUseProgram(program);
    glUniform2f(glGetUniformLocation(program,"size"),w,h);
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER,buffer);
    glBufferData(GL_ARRAY_BUFFER,vertices.size()*sizeof(Vertex),vertices.data(),GL_STREAM_DRAW);
    glDrawArrays(GL_TRIANGLES,0,int(vertices.size()));
    glBindVertexArray(0);
    glBindTexture(GL_TEXTURE_2D,0);
    glDisable(GL_BLEND);
}
