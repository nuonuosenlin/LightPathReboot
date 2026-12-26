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
uniform float time, night, grid;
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
            float outer=step(2.5,curb);
            float road=a.x<a.y?p.x-local.x:p.y-local.y;
            float seed=hash(vec2(road,side+3.*outer));
            float spacing=mix(23.,42.,seed)+outer*10.;
            float speed=5.6+seed*3.2-outer*1.9;
            float along=mod(lane.y*side-speed*time+seed*31.,spacing)-.5*spacing;
            float across=abs(curb-mix(1.38,3.57,outer));
            if(across<.76 && abs(along)<1.9){
                c=asphalt*4.;
                if(abs(along)<.87) c*=.4;
                if(abs(along)>1.52 && across>.28)
                    c=along>0.?vec3(2.,1.7,1.25):vec3(2.,.045,.018);
            }
            if(along>1.9){
                float spread=.4+.135*along;
                c+=night*vec3(.82,.69,.44)*exp(-.39*(along-1.9)-across*across/(spread*spread));
            }
            if(along< -1.9) c+=night*vec3(.52,.018,.005)*exp(1.1*(along+1.9)-across*across*1.5);
        }
    }
    vec2 lamp=vec2(abs(curb-5.5),mod(lane.y+6.,12.)-6.);
    float radius=dot(lamp,lamp);
    c+=vec3(1.,.54,.22)*(.25+night)*(.32*exp(-radius*.13)+2.*exp(-radius*12.));
    return c;
}

uniform sampler2D blocks;
struct Hit { float t; int kind; vec3 n; vec3 local; float seed; };
// The freighter in lot (-6,-3) travels bow first down the clear x=-180 lane.
// Wrap beyond the city fade. All views, including the water, use the same clock.
float freighterZ(){return 920.-mod(972.+2.4*time,1840.);}
Hit castCity(vec3 o,vec3 ray,float limit){
    Hit best=Hit(limit,0,vec3(0),vec3(0),0.);
    if(o.y>151. && ray.y>0.) return best;
    vec3 dir=mix(vec3(-1),vec3(1),greaterThanEqual(ray,vec3(0)));
    vec3 inv=dir/max(abs(ray),vec3(.000001));
    float shipZ=freighterZ();
    vec2 cell=floor((o.xz-district)/pitch);
    vec2 edge=(district+(cell+.5+.5*dir.xz)*pitch-o.xz)*inv.xz;
    vec2 delta=pitch*abs(inv.xz);
    for(int k=0;k<42;k++){
        ivec2 index=ivec2(cell)+24;
        if(any(lessThan(index,ivec2(0))) || any(greaterThanEqual(index,ivec2(48)))) break;
        // A hull straddling a cell edge is visible from both cells. Translate
        // the ray into the original lot so deck and cabin details move with it.
        vec3 localOrigin=o;
        bool emptyLane=false;
        if(index.x==18){
            if(abs(shipZ-(cell.y*pitch+4.))>34.){
                emptyLane=true;
            }else{
                index.y=21;
                localOrigin.z-=shipZ+104.;
            }
        }
        index.x*=25;
        int count=emptyLane?0:int(texelFetch(blocks,index,0).x);
        for(int j=0;j<count;j++){
            vec4 a=texelFetch(blocks,index+ivec2(1+2*j,0),0);
            vec4 b=texelFetch(blocks,index+ivec2(2+2*j,0),0);
            vec3 first=(a.xyz-localOrigin)*inv, last=(b.xyz-localOrigin)*inv;
            vec3 nearT=min(first,last),farT=max(first,last);
            float t=max(max(nearT.x,nearT.y),nearT.z);
            if(t<=.0001 || t>=min(best.t,min(farT.x,min(farT.y,farT.z)))) continue;
            best.t=t;
            best.kind=int(a.w);
            best.seed=b.w;
            best.local=localOrigin+t*ray-a.xyz;
            best.n=-dir*(t==nearT.y?vec3(0,1,0):t==nearT.x?vec3(1,0,0):vec3(0,0,1));
        }
        float travel=min(edge.x,edge.y);
        if(travel>=best.t || o.y+ray.y*travel>151.) break;
        if(edge.x<edge.y){cell.x+=dir.x;edge.x+=delta.x;}
        else{cell.y+=dir.z;edge.y+=delta.y;}
    }
    return best;
}
vec3 architecture(Hit hit,vec3 p,vec3 d){
    int k=hit.kind;
    vec3 n=hit.n;
    float seed=hit.seed;
    float bank=smoothstep(.04+.73*seed,.24+.73*seed,grid);
    float across=n.x!=0.?hit.local.z:hit.local.x;
    float daylight=1.-night;
    float face=.55+.35*abs(n.z)+.45*max(dot(n,sun),0.)+.64*max(n.y,0.);
    vec3 c=mix(vec3(.205,.146,.206),vec3(.021,.033,.079),night)*face;
    if(k==6){
        float lamp=bank*(.82+.18*sin(time*2.1));
        return vec3(.012,.06,.09)+lamp*vec3(.56,5.4,6.4);
    }
    if(k==10) return vec3(1.5,.23,.055)*(.68+night+pow(.5+.5*sin(time*2.6+seed*19.),5.));
    if(k==11) return mix(vec3(.69,.42,.21),vec3(.24,1.12,1.6),night)*(.65+bank);
    if(n.y>.5){
        vec2 tiles=fract(hit.local.xz/vec2(2.3,3.));
        c*=.83+.29*seed;
        if(k==4){
            c*=.72+.24*noise(p.xz*.8);
            if(min(tiles.x,tiles.y)<.035) c*=1.48;
            vec2 unit=mod(hit.local.xz,vec2(6.,5.))-vec2(3.,2.5);
            if(seed>.57 && max(abs(unit.x),abs(unit.y))<1.){
                c*=.4;
                if(length(unit)<.76) c+=vec3(.06)*(.6+.4*cos(7.*atan(unit.x,unit.y+.001)+time*6.));
            }
        }
    }else if(k==1 || k==2 || k==8){
        bool glass=k==2;
        vec2 panes=vec2(across,hit.local.y)/vec2(glass?2.65:3.05,k==8?2.45:3.55);
        vec2 f=fract(panes);
        float lit=hash(floor(panes)+seed*137.);
        float blinds=hash(vec2(floor(panes.y),seed));
        float on=smoothstep(.83,.90,lit+.12*night+.075*bank+.07*blinds);
        vec3 warm=mix(vec3(1.,.52,.19),vec3(.46,.75,1.),step(.67,blinds));
        vec3 window=glass?mix(vec3(.12,.102,.19),vec3(.009,.022,.057),night)*face:c*.35;
        window+=daylight*vec3(.19,.12,.12)*smoothstep(-.3,.13,d.y)*abs(n.z);
        float attenuation=1.-.84*smoothstep(335.,605.,length(p.xz));
        window+=warm*on*(.43+night*.42)*(.54+.46*blinds)*attenuation;
        if(hit.t<165.){
            float mullion=1.-smoothstep(.01,.028,abs(f.x-.5));
            window*=1.-.64*mullion;
            window*=.72+.28*smoothstep(.22,.6,f.y);
            if(f.y<.06) c*=1.35;
        }
        float pane=glass?float(f.x>.065 && f.y>.18):float(f.x>.16 && f.x<.83 && f.y>.28 && f.y<.81);
        float far=smoothstep(365.,785.,hit.t);
        c=mix(c*(.77+.49*seed),window,mix(pane,glass?.73:.35,far*.79));
        if(glass && f.y<.055) c*=1.4;
    }
    if(k==5) c=vec3(.58,.19,.045)*face*(1.-.73*night);
    if(k==3){
        c*=1.9;
        if(n.y>.5 && p.y<1.){
            if(min(hit.local.z,11.-hit.local.z)<.34) c*=vec3(1.65,1.4,.6);
            c*=.82+.18*step(.08,fract(hit.local.x*.5));
        }
        if(n.y==0. && p.y>12. && p.y<24.) c*=1.45;
    }
    if(k==7) c*=p.y<.7?vec3(.8,.16,.14):vec3(.43,.41,.6);
    if(k==8 && p.y>5.4 && n.y==0.) c+=vec3(.93,.54,.18)*step(.22,fract(across*.67));
    if(k==9) c=vec3(.37,.098,.046)*face*(.8+.18*sin(across*12.))*(1.-.75*night);
    return c;
}
vec3 districtView(vec3 origin,vec3 d,vec3 sky){
    if(d.y>.65) return sky;
    origin.y-=ground;
    float plane=origin.y/max(-d.y,.00001);
    Hit hit=castCity(origin,d,min(plane,850.));
    vec3 p=origin+hit.t*d;
    vec3 air=mix(vec3(.72,.35,.36),vec3(.08,.095,.22),night);
    float fog=smoothstep(150.,730.,hit.t);
    // Soft spill around the powered lantern, only when unobstructed.
    vec3 lamp=vec3(-288.,30.5,-68.)-origin;
    float radius=length(lamp-dot(lamp,d)*d);
    float pulse=smoothstep(.35,.63,grid)*(.83+.17*sin(time*2.1));
    if(hit.t>length(lamp)-4. && dot(lamp,d)>0.)
        air+=pulse*vec3(.7,3.,3.8)*exp(-radius*.2);
    if(hit.kind!=0){
        vec3 c=architecture(hit,p,d);
        // Keep nearby roofs dark and let distant blocks recede into coastal haze.
        c=mix(c,air,.065+.64*fog);
        c+=vec3(.56,.20,.059)*(1.-night)*exp(-length(d-sun)*5.)*fog;
        return mix(c,sky,smoothstep(670.,850.,hit.t));
    }
    if(plane>850.){
        float shore=.014*noise(d.xz*25.)+.007*noise(d.xz*79.);
        vec3 ridge=mix(air,sky,.36);
        if(d.y<0.) return mix(ridge,mix(vec3(.55,.27,.24),vec3(.04,.07,.15),night),smoothstep(0.,.075,-d.y));
        return mix(ridge,sky,smoothstep(shore-.004,shore+.002,d.y));
    }
    if(p.x>=-54. || (p.x<=-342. && abs(p.z-.47*p.x)>-.145*p.x)){
        vec3 road=street(p.xz);
        float edge=min(abs(p.x+54.),abs(p.x+342.));
        if(edge<1.7) road=mix(vec3(.39,.27,.24),vec3(.045,.068,.115),night);
        if(edge<.22) road+=vec3(.37,.61,.78)*(.33+night);
        return mix(mix(road,air,fog*.72),sky,smoothstep(680.,850.,plane));
    }
    // Reflect the same world-space lots, with animated ripples elongated along the quay.
    vec2 q=p.xz;
    float t=time;
    float swell=noise(q*vec2(.57,.092)+vec2(t*.48,-t*.11));
    float ripple=noise(q*vec2(1.82,.35)+vec2(-t*.87,t*.09));
    float chop=(swell-.5)*.59+(ripple-.5)*.41;
    vec2 stern=q-vec2(-180.,freighterZ()+14.);
    float wake=0.;
    if(stern.y>0. && stern.y<110. && abs(stern.x)<40.){
        float flank=abs(stern.x)-3.7-.29*stern.y;
        float foam=exp(-.43*flank*flank)+.52*exp(-.043*stern.x*stern.x);
        wake=foam*smoothstep(0.,4.,stern.y)*(1.-smoothstep(8.,110.,stern.y));
        chop+=wake*(.16*sin(2.7*flank+t*2.)+.39*(ripple-.5));
    }
    vec3 ref=normalize(vec3(d.x,-d.y+chop*.18,d.z+.041*(ripple-.5)));
    Hit reflection=castCity(p+vec3(0,.02,0),ref,760.);
    vec3 water=mix(vec3(.11,.16,.27),vec3(.008,.032,.085),night);
    vec3 glow=mix(vec3(1.,.44,.29),vec3(.10,.15,.34),night);
    vec3 reflected=glow;
    if(reflection.kind!=0){
        reflected=architecture(reflection,p+reflection.t*ref,ref);
        reflected=mix(reflected,air,.32*smoothstep(30.,490.,reflection.t));
    }
    float fresnel=.16+.44*pow(1.+d.y,3.);
    vec3 c=mix(water,reflected,fresnel)*(.94+.48*chop);
    float stripe=length(ref.xz-normalize(sun.xz)*length(ref.xz));
    c+=(1.-night)*vec3(1.,.40,.14)*exp(-stripe*12.)*(.24+1.9*smoothstep(.08,.32,chop));
    c+=vec3(.037,.057,.071)*smoothstep(.18,.39,chop);
    c+=wake*(.19+.81*ripple)*mix(vec3(.53,.55,.61),vec3(.048,.082,.13),night);
    float beam=length(normalize(lamp.xz)-normalize(d.xz));
    c+=pulse*vec3(.09,.94,1.12)*exp(-beam*92.)*smoothstep(.185,.32,-d.y)
         *(1.-smoothstep(.33,.58,-d.y))*smoothstep(-.15,.28,chop);
    return mix(c,mix(vec3(.55,.27,.24),vec3(.04,.07,.15),night),smoothstep(415.,850.,plane));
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
    c=districtView(eye,d,c);
    frag=vec4(c,1.);
}
)";

constexpr char indirectPass[] = R"(#version 330 core
in vec2 uv;
out vec4 frag;
uniform sampler2D hdr,depthTex;
uniform mat4 inverseVP;
vec3 world(vec2 st,float depth){
    vec4 p=inverseVP*vec4(st*2.-1.,depth*2.-1.,1.);
    return p.xyz/p.w;
}
void main(){
    // Half-resolution UVs land between depth texels. Anchor the whole
    // stencil to one full-resolution pixel so planar normals stay stable.
    ivec2 size=textureSize(depthTex,0);
    ivec2 cell=ivec2(uv*vec2(size));
    float depth=texelFetch(depthTex,cell,0).r;
    frag=vec4(0.);
    if(depth>=.99999) return;
    vec2 pixel=1./vec2(size);
    vec2 origin=(vec2(cell)+.5)*pixel;
    vec3 center=world(origin,depth);
    vec2 ex=vec2(pixel.x,0),ey=vec2(0,pixel.y);
    float l=texture(depthTex,origin-ex).r,r=texture(depthTex,origin+ex).r;
    float d=texture(depthTex,origin-ey).r,u=texture(depthTex,origin+ey).r;
    vec3 dx=cell.x>0 && (cell.x==size.x-1 || abs(l-depth)<abs(r-depth))?center-world(origin-ex,l):world(origin+ex,r)-center;
    vec3 dy=cell.y>0 && (cell.y==size.y-1 || abs(d-depth)<abs(u-depth))?center-world(origin-ey,d):world(origin+ey,u)-center;
    vec3 normal=cross(dx,dy);
    normal*=inversesqrt(max(dot(normal,normal),1e-24));
    float radius=clamp(.95/max(length(dx),.001),5.,105.);
    float angle=fract(dot(mod(floor(gl_FragCoord.xy),8.),vec2(.75488,.56984)))*6.283185;
    vec2 direction=vec2(cos(angle),sin(angle));
    vec3 bounced=vec3(0.);
    float occlusion=0.;
    for(int i=0;i<14;++i){
        float spread=(float(i)+.75)/14.;
        vec2 st=origin+round(direction*(2.+radius*spread*spread))*pixel;
        direction=mat2(-.73737,.67549,-.67549,-.73737)*direction;
        if(any(lessThan(st,vec2(0))) || any(greaterThanEqual(st,vec2(1)))) continue;
        float neighbor=texture(depthTex,st).r;
        if(neighbor>=.99999) continue;
        vec3 offset=world(st,neighbor)-center;
        float dist=length(offset);
        float facing=max(0.,dot(normal,offset)-.018)/max(dist,.025);
        occlusion+=facing*(1.-smoothstep(.05,.50,dist));
        float weight=facing*(1.-smoothstep(.22,1.08,dist));
        bounced+=min(textureLod(hdr,st,0.).rgb,vec3(1.35))*weight;
    }
    frag=vec4(bounced*.048,min(.42,.137*occlusion));
}
)";

constexpr char finalPass[] = R"(#version 330 core
in vec2 uv;
out vec4 frag;
uniform sampler2D hdr,depthTex,indirect;
uniform bool aoOn;
uniform mat4 inverseVP;
uniform float night;
float viewDepth(float z){
    return 1./(inverseVP[2].w*(z*2.-1.)+inverseVP[3].w);
}
void main(){
    vec3 c=textureLod(hdr,uv,0.).rgb;
    float depth=texture(depthTex,uv).r;
    if(aoOn && depth<.99999){
        // Bilateral upsampling rejects samples beyond the current edge.
        ivec2 size=textureSize(indirect,0);
        vec2 pos=uv*vec2(size)-.5;
        ivec2 base=ivec2(floor(pos));
        vec2 fraction=fract(pos);
        float own=viewDepth(depth);
        vec4 filtered=vec4(0.);
        float total=0.;
        for(int y=0;y<2;++y) for(int x=0;x<2;++x){
            ivec2 tap=clamp(base+ivec2(x,y),ivec2(0),size-1);
            vec2 st=(vec2(tap)+.5)/vec2(size);
            float z=texture(depthTex,st).r;
            float weight=(x==0?1.-fraction.x:fraction.x)*(y==0?1.-fraction.y:fraction.y);
            weight*=1.-smoothstep(.035,.12+own*.013,abs(own-viewDepth(z)));
            filtered+=texelFetch(indirect,tap,0)*weight;
            total+=weight;
        }
        filtered/=max(.22,total);
        c=c*(1.-filtered.a)+filtered.rgb*sqrt(clamp(c,vec3(.009),vec3(.76)));
    }
    vec3 bloom=vec3(0);
    for(int i=2;i<=5;i++){
        vec3 s=textureLod(hdr,uv,float(i)).rgb;
        float peak=max(s.r,max(s.g,s.b));
        bloom+=s*smoothstep(.63,1.55,peak)/(1.+.24*peak);
    }
    c=max(vec3(0.),(c+.031*bloom)*mix(.96,1.055,night));
    // Keep dark surfaces legible without raising true black.
    float peak=max(c.r,max(c.g,c.b));
    c*=1.+.14*(1.-smoothstep(.012,.14,peak));
    peak=max(c.r,max(c.g,c.b));
    float chroma=(peak-min(c.r,min(c.g,c.b)))/max(peak,.0001);
    // Compress the brightest channel first, preserving RGB ratios in the
    // shoulder. Blend with the ACES fit for low-chroma surfaces.
    vec3 ratio=c/max(.0001,peak);
    float excess=max(0.,peak-.76);
    c*=1./(1.+.225*excess);
    vec3 film=(c*(2.51*c+.03))/(c*(2.43*c+.59)+.14);
    float top=max(film.r,max(film.g,film.b));
    float spectral=smoothstep(.48,.93,chroma)*smoothstep(.34,2.,peak);
    c=mix(film,ratio*top,.48*spectral);
    c=clamp(c,0.,1.);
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
uniform vec4 clipPlane;
uniform sampler2DArrayShadow shadows;
uniform float time, height, night, pulse;
uniform int pathCount, splitPath, prismPath, corePath;
uniform vec3 pathA[64], pathB[64], flux[64];
out vec3 tint;
out float energy;
float rand(float i){return fract(sin(i*12.9898)*43758.5453);}
void main(){
    float i=float(gl_VertexID)+1.;
    vec3 p=vec3(rand(i),rand(i+5312.),rand(i+9312.))*vec3(14.8,4.36,15.4)-vec3(7.4,-.25,7.7);
    if(i>1850.) p=vec3(3.2,2.,-14.65)+(vec3(rand(i),rand(i+5312.),rand(i+9312.))-.5)*vec3(3.25,3.4,11.4);
    if(i>2350.) p=vec3(3.2,1.64,-25.)+(vec3(rand(i),rand(i+5312.),rand(i+9312.))-.5)*vec3(11.,2.8,7.8);
    bool dense=i>4130.;
    if(dense){
        // Fixed world-space particle beds; rotation and occlusion change only
        // illumination, never particle positions.
        vec3 h=vec3(rand(i+31.),rand(i+57.),rand(i+632.))-.5;
        p=i<=22130.?vec3(0,1.44,0)+h*vec3(15.5,.56,15.5)
                    :vec3(3.2,1.44,-27.2)+h*vec3(15.5,.56,12.8);
    }
    if(i>40130.) p=vec3(3.2,1.44,i>58130.?-61.7:-43.5)
        +(vec3(rand(i+31.),rand(i+57.),rand(i+632.))-.5)*vec3(15.5,.56,15.);
    p+=.16*vec3(sin(time*.37+i),cos(time*.53+i*5.),sin(time*.41+i*3.));
    vec3 q=(lightVP*vec4(p,1)).xyz*.5+.5;
    float lit=texture(shadows,vec4(q.xy,3.,q.z-.00015))*(1.-smoothstep(.31,.55,night));
    tint=mix(vec3(1.,.59,.27),vec3(.35,.63,1.),night);
    if(i>3950. && !dense){
        vec3 dir=normalize(vec3(rand(i),rand(i+211.),rand(i+37.))-.5);
        p=vec3(.4,1.44,-5.77)+dir*pulse*(.2+.75*rand(i+4.));
        p.y+=pulse*.29;
        tint=vec3(.22,1.45,2.4);
    }
    gl_Position=vp*vec4(p,1.);
    gl_ClipDistance[0]=dot(clipPlane,vec4(p,1.));
    float z=max(.01,gl_Position.w);
    gl_PointSize=clamp(height*(.004+.016*rand(i+120.))/z,1.35,6.);
    energy=(.028+mix(lit*.94,.22,night))*smoothstep(.3,1.6,z)*(1.-smoothstep(6.,16.,z));
    if(i>3950. && !dense){
        energy=1.-smoothstep(.18,1.,pulse);
        return;
    }
    if(i>2350.) energy=.055*smoothstep(.2,1.5,z);
    vec3 scatter=vec3(0);
    bool second=p.z< -20.65;
    bool third=p.z< -35.68;
    bool core=p.z< -53.5;
    int last=core?pathCount:third?corePath:(second?prismPath:splitPath);
    for(int j=core?corePath:third?prismPath:(second?splitPath:0);j<last;++j){
        vec3 axis=pathB[j]-pathA[j];
        float t=dot(p-pathA[j],axis)/max(dot(axis,axis),1e-6);
        if(t<0. || t>1.) continue;
        vec3 delta=pathA[j]+axis*t-p;
        scatter+=flux[j]*exp(-dot(delta,delta)*68.)*(third && !core && j>prismPath?3.:1.);
    }
    float focus=smoothstep(.14,.78,z)*(1.-smoothstep(7.,16.,z));
    if(dense){
        gl_PointSize=clamp(height*(.004+.011*rand(i+120.))/z,1.9,5.);
        tint=scatter*vec3(1.3,1.5,1.7);
        energy=focus*(.9+3.5*rand(i+56.));
        if(max(tint.x,max(tint.y,tint.z))<.009) gl_Position=vec4(2,2,2,1);
    }else{
        tint=tint*energy+scatter*focus*1.8;
        energy=1.;
    }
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
