#pragma once

namespace dusk {
constexpr char fullscreen[] = R"(#version 330 core
out vec2 uv;
void main(){
    uv = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2);
    gl_Position = vec4(2.*uv-1.,1.,1.);
}
)";

constexpr char sky[] = R"(#version 330 core
in vec2 uv;
out vec4 frag;
uniform mat4 inverseVP;
uniform vec3 eye, sun;
uniform bool probe;
uniform float time, night;
float hash(vec2 p){
    vec3 q=fract(p.xyx*vec3(.1031,.1030,.0973));
    q+=dot(q,q.yzx+33.33);
    return fract((q.x+q.y)*q.z);
}
float noise(vec2 p){
    vec2 i=floor(p), f=fract(p);
    f=f*f*(3.-2.*f);
    return mix(mix(hash(i),hash(i+vec2(1,0)),f.x),
               mix(hash(i+vec2(0,1)),hash(i+1.),f.x),f.y);
}
float clouds(vec2 p){
    float a=.53, v=0.;
    for(int i=0;i<6;i++){
        v+=a*noise(p);
        p=mat2(1.68,1.2,-1.2,1.68)*p+13.;
        a*=.49;
    }
    return v;
}
// Local city blocks below the laboratory. All dimensions are in world metres.
const float pitch=36.;
const float ground=-62.;
const vec2 district=vec2(18.,-14.);
vec3 street(vec2 p){
    vec2 local=mod(p-district+18.,pitch)-18.;
    vec2 a=abs(local);
    float curb=min(a.x,a.y);
    vec3 asphalt=mix(vec3(.059,.054,.094),vec3(.009,.014,.032),night);
    vec3 c=asphalt*(.85+.28*noise(p*.9));
    if(curb>5.) {
        c=asphalt*2.7;
        if(curb>7.5) c*=vec3(.43,.76,.59);
        if(curb>6.8 && curb<9.8){
            vec2 tree=vec2(curb-8.3,mod(a.x+a.y-curb,4.5)-2.25);
            if(length(tree)<1.38) c=vec3(.024,.084,.066)*(.55+noise(p*2.))*(1.-.68*night);
        }
        if(curb<5.23) c*=1.7;
    }
    // Painted centre lines, dashes and pedestrian crossings.
    vec2 lane=a.x<a.y?vec2(local.x,p.y):vec2(local.y,p.x);
    if(max(a.x,a.y)>5.){
        if(curb<.095) c+=vec3(.48,.28,.073);
        if(abs(curb-2.5)<.07 && mod(lane.y,5.)<2.) c+=.19;
        if(abs(curb-4.65)<.07) c+=.24;
        if(abs(max(a.x,a.y)-6.2)<.85 && curb<4.5 && mod(curb,.73)<.4) c+=.25;
        if(curb<4.6){
            float side=sign(lane.x);
            float along=mod(lane.y*side-6.*time+side*9.,26.)-13.;
            float across=abs(curb-1.48);
            if(across<.76 && abs(along)<1.9){
                c=asphalt*4.;
                if(abs(along)<.87) c*=.4;
                if(abs(along)>1.52 && across>.28)
                    c=along>0.?vec3(2.,1.7,1.25):vec3(2.,.045,.018);
            }
            if(along>1.9) c+=night*vec3(.45,.33,.19)*exp(-.38*(along-1.9)-across*across);
        }
    }
    vec2 lamp=vec2(abs(curb-5.5),mod(lane.y+6.,12.)-6.);
    float radius=dot(lamp,lamp);
    c+=vec3(1.,.54,.22)*(.25+night)*(.32*exp(-radius*.13)+2.*exp(-radius*12.));
    return c;
}

vec3 districtView(vec3 origin,vec3 d,vec3 haze){
    float distanceHit=(ground-origin.y)/d.y;
    vec3 c=street(origin.xz+distanceHit*d.xz);
    // Traverse the street grid front to back, intersect the roof and side planes
    // of each block. This keeps the skyline, windows and reflections in parallax.
    vec2 stepDir=mix(vec2(-1),vec2(1),greaterThanEqual(d.xz,vec2(0)));
    vec2 inv=stepDir/max(abs(d.xz),vec2(.00001));
    vec2 cell=floor((origin.xz-district)/pitch);
    vec2 tEdge=(district+(cell+.5+.5*stepDir)*pitch-origin.xz)*inv;
    for(int i=0;i<16;i++){
        float seed=hash(cell+11.);
        vec2 center=district+(cell+.5)*pitch;
        vec2 halfSize=vec2(7.8,7.6)+vec2(seed,hash(cell+5.))*3.;
        float roof=ground+11.+seed*34.;
        // The centre column is occupied by the research buildings.
        if(cell.x!=-1. || abs(center.y+14.)>38.){
            vec2 entry=(center-halfSize*stepDir-origin.xz)*inv;
            vec2 leave=(center+halfSize*stepDir-origin.xz)*inv;
            float top=(roof-origin.y)/d.y;
            float hit=max(top,max(entry.x,entry.y));
            if(hit>0. && hit<min(distanceHit,min(leave.x,leave.y))){
                distanceHit=hit;
                vec3 pt=origin+d*hit;
                vec2 uv=pt.xz-center;
                vec2 rim=halfSize-abs(uv);
                if(hit==top){
                    c=mix(vec3(.27,.19,.22),vec3(.043,.053,.105),night)*(.7+.5*seed);
                    c*=.9+.2*noise(pt.xz*.7);
                    if(min(rim.x,rim.y)<.32) c*=1.65;
                    if(min(rim.x,rim.y)>.32 && min(rim.x,rim.y)<.7) c*=.42;
                    float style=hash(cell+21.);
                    if(seed>.5) uv=-uv;
                    if(style<.33 && min(rim.x,rim.y)>1.){
                        vec2 tile=fract(uv/vec2(1.8,3.));
                        if(tile.x>.045 && tile.y>.09 && abs(uv.x)>.77)
                            c=mix(vec3(.064,.071,.147),vec3(.017,.036,.072),night);
                    }else if(style<.6 && min(rim.x,rim.y)>1.){
                        if(abs(uv.x)>1.1 && abs(uv.y)>.84)
                            c=vec3(.052,.115,.084)*(.65+noise(pt.xz*2.))*(1.-.65*night);
                    }
                    vec2 hut=uv+halfSize*.34;
                    if(abs(hut.x-.6)<3.3 && abs(hut.y)<2.55) c*=.42;
                    if(abs(hut.x)<3. && abs(hut.y)<2.4) c+=vec3(.098,.094,.13);
                    if(style>=.6 && uv.x>1. && uv.x<5. && abs(uv.y)<4.){
                        vec2 vent=mod(uv-vec2(1.,0.),2.)-1.;
                        c*=length(vent)<.73?.36+.21*step(.45,fract(vent.y*5.)):1.4;
                    }
                    if(max(rim.x,rim.y)<.64) c+=vec3(1.,.13,.046)*night;
                }else{
                    vec2 facade=vec2(entry.x>entry.y?uv.y:uv.x,pt.y-ground);
                    vec2 grid=facade/vec2(2.35,3.35);
                    vec2 f=fract(grid);
                    c=mix(vec3(.108,.078,.14),vec3(.016,.021,.05),night);
                    if(entry.x>entry.y)c*=.65;
                    c*=.66+.55*seed;
                    if(f.y<.075) c*=1.45;
                    if(f.x>.14 && f.x<.83 && f.y>.31 && f.y<.76){
                        float light=hash(floor(grid)+seed*17.);
                        c*=.54;
                        if(light>.86-.23*night) c+=mix(vec3(1.,.56,.23),vec3(.47,.74,1.),step(.9,light))*(.28+night*.68);
                    }
                }
                break;
            }
        }
        if(min(tEdge.x,tEdge.y)>min(distanceHit,330.)) break;
        if(tEdge.x<tEdge.y){cell.x+=stepDir.x;tEdge.x+=pitch*abs(inv.x);}
        else {cell.y+=stepDir.y;tEdge.y+=pitch*abs(inv.y);}
    }
    float fog=smoothstep(45.,300.,distanceHit);
    vec3 air=mix(vec3(.51,.23,.35),vec3(.065,.072,.20),night);
    return mix(mix(c,air,.53*fog),haze,smoothstep(190.,330.,distanceHit));
}


void main(){
    vec4 w=inverseVP*vec4(uv*2.-1.,1.,1.);
    vec3 d=normalize(w.xyz-eye*w.w);
    if(probe){
        vec2 a=(uv-.5)*vec2(6.2831853,3.1415926);
        d=vec3(cos(a.x)*cos(a.y),sin(a.y),sin(a.x)*cos(a.y));
    }
    float h=max(d.y,0.), r=length(d-sun);
    vec3 c=mix(vec3(2.1,.67,.39),vec3(.21,.14,.53),smoothstep(.0,.235,h));
    c=mix(c,vec3(.034,.061,.26),smoothstep(.19,.65,h));
    vec2 p=d.xz/(h+.085)*1.6+vec2(time*.009,0.);
    float n=clouds(p+clouds(.58*p)*1.4);
    float wisps=clouds(p*2.8+vec2(-.017*time,3.));
    n+=.20*(wisps-.5);
    float cover=smoothstep(.43,.62,n)*smoothstep(.01,.10,h);
    vec3 cloud=mix(vec3(2.,.66,.48),vec3(.18,.105,.32),smoothstep(.41,.72,n+h*.28));
    cloud+=vec3(.61,.24,.13)*(1.-smoothstep(.43,.57,n))*smoothstep(.32,.7,wisps);
    c=mix(c,cloud,cover);
    float corona=exp(-r*4.5)+.12*exp(-abs(r-.093)*105.);
    c+=corona*vec3(.51,.18,.04)*(1.-.7*cover);
    c+=vec3(1.,.46,.15)*(1.8*exp(-r*9.)+.008/(r*r+.001)
       +14.*(1.-smoothstep(.019,.022,r)))*(1.-.75*cover)*smoothstep(-.02,.055,sun.y);
    vec2 stars=vec2(atan(d.z,d.x),asin(clamp(d.y,-1.,1.)))*220.;
    float sparkle=smoothstep(.987,1.,hash(floor(stars)))*(1.-smoothstep(.05,.38,length(fract(stars)-.5)));
    sparkle*=.74+.26*sin(time*1.6+hash(floor(stars))*287.);
    vec3 blue=mix(vec3(.12,.09,.32),vec3(.008,.013,.08),smoothstep(.0,.48,h));
    blue+=vec3(.075,.055,.16)*cover+sparkle*(1.-cover)*smoothstep(.03,.2,h);
    c=mix(c,blue,night);
    // Three distant belts with parallax, roof equipment and irregular lit windows.
    for(int i=0;i<3;i++){
        float layer=float(i), distanceToBelt=360.-layer*125.;
        vec3 v=d+eye/distanceToBelt;
        float x=atan(v.z,-v.x)*(35.-8.*layer)+52.*layer;
        float id=floor(x), u=fract(x), b=hash(vec2(id,layer));
        float y=v.y+.055+layer*.062;
        float roof=.046+.089*b*b;
        if(abs(u-.5)<.19) roof+=.009;
        if(abs(u-.5)<.018 && b>.8) roof+=.031;
        float beacon=length(vec2((u-.5)/(35.-8.*layer),y-(.046+.089*b*b+.04)));
        if(b>.8) c+=night*vec3(3.,.035,.012)*exp(-beacon*660.)*pow(.5+.5*sin(time*2.7+b*28.),4.);
        if(y<roof && (u<.93 || y<.008)){
            vec3 wall=mix(vec3(.36,.16,.28),vec3(.034,.031,.091),layer*.44);
            if(b>.64 && b<.8 && abs(u-.5)>.28 && y>roof-.016) continue;
            wall=mix(wall,wall*vec3(.09,.18,.42),night);
            wall*=.68+b*.42+step(.71,u)*.44;
            vec2 cell=vec2(u*9.,y*205.);
            vec2 f=fract(cell);
            if(f.x<.59 && f.y<.39 && hash(floor(cell)+id*23.)>.79-night*.19)
                wall+=vec3(1.,.56,.22)*(.26+b*.74+night*.38);
            wall+=vec3(.09,.11,.22)*night*step(.965,fract(y*68.))*step(.78,b);
            float haze=(.29-.11*layer)*(1.-smoothstep(.0,.16,abs(v.y)));
            wall=mix(wall,mix(vec3(1.,.42,.39),vec3(.12,.11,.32),night),haze);
            c=wall+(1.-night)*vec3(.72,.25,.24)*exp(-r*4.)/(layer+1.);
        }
    }
    if(d.y<-.035) c=districtView(eye,d,c);
    frag=vec4(c,1.);
}
)";

constexpr char finalPass[] = R"(#version 330 core
in vec2 uv;
out vec4 frag;
uniform sampler2D hdr;
uniform sampler2D depthTex;
uniform bool aoOn;
uniform mat4 inverseVP;
uniform float night;
vec3 reconstruct(vec2 st,float z){
    vec4 q=inverseVP*vec4(st*2.-1.,z*2.-1.,1.);
    return q.xyz/q.w;
}
void main(){
    float depth=texture(depthTex,uv).r;
    vec3 center=reconstruct(uv,depth);
    vec3 dx=dFdx(center), dy=dFdy(center);
    vec3 c=textureLod(hdr,uv,0.).rgb;
    vec2 pixel=1./vec2(textureSize(depthTex,0));
    if(aoOn && depth<.99999){
        vec3 n=cross(dx,dy);
        n*=inversesqrt(max(dot(n,n),1e-24));
        float radius=clamp(.64/max(length(dx),.0001),5.,110.);
        float angle=fract(dot(floor(gl_FragCoord.xy),vec2(.75488,.56984)))*6.283185;
        vec2 dir=vec2(cos(angle),sin(angle));
        float occlusion=0.;
        vec3 bounce=vec3(0);
        // World-space horizon weights and a short-range diffuse color bleed estimate.
        for(int i=0;i<20;++i){
            float f=(float(i)+.6)/20.;
            vec2 st=uv+round(dir*(1.+radius*f*f))*pixel;
            dir=mat2(-.73737,.67549,-.67549,-.73737)*dir;
            if(any(lessThan(st,vec2(0))) || any(greaterThan(st,vec2(1)))) continue;
            vec3 v=reconstruct(st,texture(depthTex,st).r)-center;
            float dist=length(v);
            float weight=max(0.,(dot(n,v)-.006)/max(.001,dist)-.055)*(1.-smoothstep(.04,.65,dist));
            occlusion+=weight;
            bounce+=weight*min(textureLod(hdr,st,2.).rgb,vec3(1.8));
        }
        c*=1.-min(.63,.145*occlusion);
        c+=bounce*.020*sqrt(max(c,vec3(.015)));
    }
    vec3 bloom=vec3(0);
    for(int i=2;i<=5;i++){
        vec3 s=textureLod(hdr,uv,float(i)).rgb;
        float peak=max(s.r,max(s.g,s.b));
        bloom+=s*smoothstep(.55,1.4,peak);
    }
    c=(c+.058*bloom)*mix(.94,1.055,night);
    // ACES fit by Krzysztof Narkowicz (CC0).
    c=clamp((c*(2.51*c+.03))/(c*(2.43*c+.59)+.14),0.,1.);
    frag=vec4(pow(c,vec3(1./2.2)),1.);
}
)";

// Edge-directed FXAA on display-referred color. UI is drawn after this pass.
constexpr char fxaa[] = R"(#version 330 core
in vec2 uv;
out vec4 frag;
uniform sampler2D imageTex;
uniform bool aaOn;
float luma(vec3 c){return dot(c,vec3(.299,.587,.114));}
void main(){
    vec2 px=1./vec2(textureSize(imageTex,0));
    vec3 center=texture(imageTex,uv).rgb;
    if(!aaOn){frag=vec4(center,1);return;}
    float m=luma(center);
    float a=luma(texture(imageTex,uv+px*vec2(-1,1)).rgb);
    float b=luma(texture(imageTex,uv+px).rgb);
    float c=luma(texture(imageTex,uv-px).rgb);
    float d=luma(texture(imageTex,uv+px*vec2(1,-1)).rgb);
    float lo=min(m,min(min(a,b),min(c,d))), hi=max(m,max(max(a,b),max(c,d)));
    if(hi-lo<max(.036,hi*.11)){frag=vec4(center,1);return;}
    vec2 dir=vec2(c+d-a-b,a+c-b-d);
    float reduce=max(.008,(a+b+c+d)*.03125);
    dir=px*clamp(dir/(min(abs(dir.x),abs(dir.y))+reduce),-6.,6.);
    vec3 narrow=.5*(texture(imageTex,uv-dir/6.).rgb+texture(imageTex,uv+dir/6.).rgb);
    vec3 wide=.5*narrow+.25*(texture(imageTex,uv-dir*.5).rgb+texture(imageTex,uv+dir*.5).rgb);
    float l=luma(wide);
    frag=vec4(mix(center,l<lo||l>hi?narrow:wide,.85),1.);
}
)";

constexpr char motes[] = R"(#version 330 core
uniform mat4 vp, lightVP;
uniform sampler2DArrayShadow shadows;
uniform float time, height, night, pulse;
uniform int pathCount;
uniform vec3 pathA[16], pathB[16], flux[16];
out vec3 tint;
out float energy;
float rand(float i){return fract(sin(i*12.9898)*43758.5453);}
void main(){
    float i=float(gl_VertexID)+1.;
    vec3 p=vec3(rand(i),rand(i+5312.),rand(i+9312.))*vec3(14.8,4.36,15.4)-vec3(7.4,-.25,7.7);
    if(i>1850.) p=vec3(3.2,2.,-14.65)+(vec3(rand(i),rand(i+5312.),rand(i+9312.))-.5)*vec3(3.25,3.4,11.4);
    if(i>2350.) p=vec3(3.2,1.64,-25.)+(vec3(rand(i),rand(i+5312.),rand(i+9312.))-.5)*vec3(11.,2.8,7.8);
    p+=.16*vec3(sin(time*.37+i),cos(time*.53+i*5.),sin(time*.41+i*3.));
    vec3 q=(lightVP*vec4(p,1)).xyz*.5+.5;
    float lit=texture(shadows,vec4(q.xy,3.,q.z-.00015))*(1.-smoothstep(.31,.55,night));
    tint=mix(vec3(1.,.59,.27),vec3(.35,.63,1.),night);
    if(i>3950.){
        vec3 dir=normalize(vec3(rand(i),rand(i+211.),rand(i+37.))-.5);
        p=vec3(.4,1.44,-5.77)+dir*pulse*(.2+.75*rand(i+4.));
        p.y+=pulse*.29;
        tint=vec3(.22,1.45,2.4);
    }
    gl_Position=vp*vec4(p,1.);
    float z=max(.01,gl_Position.w);
    gl_PointSize=clamp(height*(.004+.016*rand(i+120.))/z,1.35,6.);
    energy=(.028+mix(lit*.94,.22,night))*smoothstep(.3,1.6,z)*(1.-smoothstep(6.,16.,z));
    if(i>2350.){
        energy=.055*smoothstep(.2,1.5,z);
        for(int j=0;j<pathCount;++j){
            vec3 axis=pathB[j]-pathA[j];
            float t=clamp(dot(p-pathA[j],axis)/max(dot(axis,axis),1e-6),0.,1.);
            vec3 delta=pathA[j]+axis*t-p;
            tint+=flux[j]*exp(-dot(delta,delta)*18.)*29.;
        }
    }
    if(i>3950.) energy=1.-smoothstep(.18,1.,pulse);
}
)";
constexpr char dust[] = R"(#version 330 core
in float energy;
in vec3 tint;
out vec4 frag;
void main(){
    float r=length(gl_PointCoord-.5);
    frag=vec4(tint,energy*(1.-smoothstep(.02,.5,r)));
}
)";
} // namespace dusk
