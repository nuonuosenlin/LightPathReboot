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
uniform float time;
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
void main(){
    vec4 w=inverseVP*vec4(uv*2.-1.,1.,1.);
    vec3 d=normalize(w.xyz-eye*w.w);
    float h=max(d.y,0.), r=length(d-sun);
    vec3 c=mix(vec3(2.1,.67,.39),vec3(.21,.14,.53),smoothstep(.0,.235,h));
    c=mix(c,vec3(.034,.061,.26),smoothstep(.19,.65,h));
    vec2 p=d.xz/(h+.085)*1.6+vec2(time*.009,0.);
    float n=clouds(p+clouds(.58*p)*1.4);
    float cover=smoothstep(.43,.62,n)*smoothstep(.01,.10,h);
    vec3 cloud=mix(vec3(2.,.66,.48),vec3(.18,.105,.32),smoothstep(.41,.72,n+h*.28));
    c=mix(c,cloud,cover);
    c+=vec3(1.,.46,.15)*(1.8*exp(-r*9.)+.008/(r*r+.001)
       +14.*(1.-smoothstep(.019,.022,r)))*(1.-.75*cover);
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
        if(y<roof && (u<.93 || y<.008)){
            vec3 wall=mix(vec3(.36,.16,.28),vec3(.034,.031,.091),layer*.44);
            wall*=.68+b*.42+step(.71,u)*.44;
            vec2 cell=vec2(u*9.,y*205.);
            vec2 f=fract(cell);
            if(f.x<.59 && f.y<.39 && hash(floor(cell)+id*23.)>.79)
                wall+=vec3(1.,.56,.22)*(.26+b*.74);
            c=wall+vec3(.72,.25,.24)*exp(-r*4.)/(layer+1.);
        }
    }
    frag=vec4(c,1.);
}
)";

constexpr char finalPass[] = R"(#version 330 core
in vec2 uv;
out vec4 frag;
uniform sampler2D hdr;
uniform float glow;
void main(){
    vec3 c=textureLod(hdr,uv,0.).rgb;
    vec3 bloom=vec3(0);
    for(int i=2;i<=5;i++){
        vec3 sampleColor=textureLod(hdr,uv,float(i)).rgb;
        bloom+=max(sampleColor-.48,vec3(0));
    }
    c+=glow*.083*bloom;
    // ACES fit by Krzysztof Narkowicz (CC0).
    c=clamp((c*(2.51*c+.03))/(c*(2.43*c+.59)+.14),0.,1.);
    frag=vec4(pow(c,vec3(1./2.2)),1.);
}
)";

constexpr char motes[] = R"(#version 330 core
uniform mat4 vp, lightVP;
uniform sampler2DArrayShadow shadows;
uniform float time, height;
out float energy;
float rand(float i){return fract(sin(i*12.9898)*43758.5453);}
void main(){
    float i=float(gl_VertexID)+1.;
    vec3 p=vec3(rand(i),rand(i+5312.),rand(i+9312.))*vec3(14.8,4.36,15.4)-vec3(7.4,-.25,7.7);
    p+=.16*vec3(sin(time*.37+i),cos(time*.53+i*5.),sin(time*.41+i*3.));
    vec3 q=(lightVP*vec4(p,1)).xyz*.5+.5;
    float lit=texture(shadows,vec4(q.xy,3.,q.z-.00015));
    gl_Position=vp*vec4(p,1.);
    float z=max(.01,gl_Position.w);
    gl_PointSize=clamp(height*(.004+.016*rand(i+120.))/z,1.35,6.);
    energy=(.028+lit*.94)*smoothstep(.3,1.6,z)*(1.-smoothstep(6.,16.,z));
}
)";
constexpr char dust[] = R"(#version 330 core
in float energy;
out vec4 frag;
void main(){
    float r=length(gl_PointCoord-.5);
    frag=vec4(1.,.59,.27,energy*(1.-smoothstep(.02,.5,r)));
}
)";
} // namespace dusk
