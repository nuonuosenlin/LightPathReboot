#include "renderer.hpp"
#include <fstream>
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_JPEG
#define STBI_ONLY_PNG
#define STBI_NO_STDIO
#include <stb_image.h>
#include "dusk.hpp"
#include "harbor.hpp"
#include "volume.hpp"

#include <glad/gl.h>
#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <glm/trigonometric.hpp>
#include <algorithm>
#include <array>
#include <cstddef>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

constexpr int shadowSize = 2048;
constexpr int maxSpots = 4;

constexpr int cubeVertexCount = 36;

const char* shadowVertex = R"(#version 330 core
layout (location = 0) in vec3 aPosition;
uniform mat4 uModel;
uniform mat4 uLightViewProjection;
layout(location=2) in vec4 componentCenter;
layout(location=3) in vec4 componentSize;
uniform bool structure;

void main()
{
    vec4 p=structure?vec4(componentCenter.xyz+aPosition*componentSize.xyz,1.):uModel*vec4(aPosition,1.);
    gl_Position=uLightViewProjection*p;
}
)";

const char* shadowFragment = R"(#version 330 core
void main() {}
)";

const char* boxVertex = R"(#version 330 core
layout (location = 0) in vec3 aPosition;
layout (location = 1) in vec3 aNormal;
uniform mat4 uModel;
uniform mat3 uNormalMatrix;
uniform mat4 uViewProjection;
uniform vec4 uClipPlane;
out vec3 vPosition;
out vec3 vNormal;
flat out vec3 objectSize;
flat out vec3 objectX;
flat out vec3 objectOffset;
layout(location=2) in vec4 componentCenter;
layout(location=3) in vec4 componentSize;
layout(location=4) in vec4 componentColor;
layout(location=5) in float componentMaterial;
flat out float instanceMaterial;
uniform bool structure;
flat out vec4 finish;
flat out vec2 surfaceParams;
void main()
{
    vec4 world = uModel * vec4(aPosition, 1.0);
    vPosition = world.xyz;
    vNormal = uNormalMatrix * aNormal;
    objectSize=vec3(length(uModel[0].xyz),length(uModel[1].xyz),length(uModel[2].xyz));
    objectX=normalize(uModel[0].xyz);
    objectOffset=uModel[3].xyz;
    finish=componentColor;
    instanceMaterial=componentMaterial;
    surfaceParams=vec2(componentCenter.w,componentSize.w);
    if(structure){
        objectSize=componentSize.xyz;
        objectX=vec3(1,0,0);
        objectOffset=componentCenter.xyz;
        vNormal=aNormal;
        vPosition=objectOffset+aPosition*objectSize;
        world=vec4(vPosition,1.);
    }
    gl_ClipDistance[0] = dot(world, uClipPlane);
    gl_Position = uViewProjection * world;
}
)";

const char* boxFragment = R"(#version 330 core
in vec3 vPosition;
in vec3 vNormal;
flat in vec3 objectSize;
flat in vec3 objectX;
flat in vec3 objectOffset;
flat in vec4 finish;
flat in vec2 surfaceParams;
uniform bool structure;
out vec4 fragColor;
uniform vec3 uEye;
uniform vec3 uColor;
uniform float uEmission;
flat in float instanceMaterial;
uniform int uMaterial;
uniform vec4 profiles[14];
// Same order as Material. Keep optical glass out of the architectural glass path.
const int PLAIN=0,EPOXY=1,PLASTER=2,COATING=3,ALUMINIUM=4,STEEL=5,COPPER=6,
          POLYMER=7,RUBBER=8,CLOTH=9,PAPER=10,GLAZING=11,LAMINATE=12,TREAD=13;
uniform sampler2DArray micro;
vec3 brushAxis=vec3(0);
float brushAmount=0.;
uniform float uOpacity;
uniform float uRoughness;
uniform float uMetalness;
uniform sampler2DArray baseMap, normalMap, armMap, rawShadow;
uniform sampler2D environment;
uniform bool texturesOn, softShadows, probeOn;
uniform float coreCharge;
float metal;
vec3 skyLight(vec3 dir,float lod){
    vec2 st=vec2(atan(dir.z,dir.x)/6.2831853,asin(clamp(dir.y,-1.,1.))/3.1415926)+.5;
    return textureLod(environment,st,lod).rgb;
}
uniform int uLightCount;
uniform vec4 uLightPositions[18];
uniform vec4 uLightColors[18];
uniform sampler2DArrayShadow uShadowMap;
uniform int uSpotCount;
uniform mat4 uLightViewProjection[4];
uniform vec4 uSpotPositions[3];
uniform vec4 uSpotDirections[3];
uniform vec4 uSpotColors[3];
uniform float uSpotRange[3];
uniform vec3 uBeamSpotCenter;
uniform vec3 uBeamSpotNormal;
uniform vec3 uBeamSpotColor;
uniform sampler2D uMirrorTexture;
uniform vec3 uMirrorNormal;
uniform vec2 uViewportSize;
uniform sampler2D uFloor, uWindow, uRight, behindGlass;
uniform mat4 uViewProjection;
uniform bool opticalGlass;
uniform float uNight, uLeftX;
uniform bool uPlanar;
uniform vec3 uSun;
uniform int pathCount, splitPath, prismPath, corePath;
uniform vec2 boots[2];
uniform vec3 pathA[64], pathB[64], flux[64];
uniform float fan[64];
uniform vec4 uBases[24];
uniform int uBaseCount;

float grain(vec2 p) {
    vec3 a=fract(p.xyx*vec3(.1031,.103,.0973));
    a+=dot(a,a.yzx+33.33);
    return fract((a.x+a.y)*a.z);
}
vec3 evaluateLight(vec3 normal, vec3 viewDir, vec3 lightDir, vec3 color, float roughness)
{
    float nDotL = max(dot(normal, lightDir), 0.0);
    float nDotV = max(dot(normal, viewDir), 0.001);
    vec3 halfway = lightDir + viewDir;
    halfway *= inversesqrt(max(dot(halfway, halfway), 0.0001));
    float nDotH = clamp(dot(normal, halfway), 0.0, 1.0);
    // A rounded dot product slightly above one makes a negative base in GLSL pow()
    // contaminate the HDR mip chain and spread into a square in Bloom.
    float vDotH = clamp(dot(viewDir, halfway), 0.0, 1.0);
    float alphaSquared = pow(roughness, 4.0);
    float distributionDenom = nDotH * nDotH * (alphaSquared - 1.0) + 1.0;
    float distribution = alphaSquared / (3.141593 * distributionDenom * distributionDenom);
    if(brushAmount>0.){
        // Elliptical GGX lobe. The short axis follows the machining lines.
        vec3 tangent=normalize(brushAxis-normal*dot(brushAxis,normal));
        vec2 v=vec2(dot(halfway,tangent),dot(halfway,cross(normal,tangent)));
        float ratio=1.-brushAmount;
        v*=vec2(1./ratio,ratio)/sqrt(alphaSquared);
        float q=dot(v,v)+nDotH*nDotH;
        distribution=1./max(.00001,3.141593*alphaSquared*q*q);
    }
    float k = pow(roughness + 1.0, 2.0) / 8.0;
    float geometry = nDotV / (nDotV * (1.0 - k) + k) * nDotL / (nDotL * (1.0 - k) + k);
    vec3 f0 = mix(vec3(0.04), color, metal);
    vec3 fresnel = f0 + (1.0 - f0) * pow(1.0 - vDotH, 5.0);
    vec3 diffuse = (1.0 - fresnel) * (1.0 - metal) * color / 3.141593;
    vec3 specular = distribution * geometry * fresnel / max(4.0 * nDotV * nDotL, 0.001);
    return (diffuse + specular) * nDotL;
}

float falloff(float distanceSquared, float radius)
{
    float ratio = distanceSquared / (radius * radius);
    float cutoff = max(1.0 - ratio * ratio, 0.0);
    return cutoff * cutoff / max(distanceSquared, 0.30);
}

// Invert the actual orthographic sun and perspective lamp projections.
float lightDistance(int i,float depth){
    if(i==3) return 1.+59.*depth;
    float farPlane=uSpotRange[min(i,2)];
    return .16*farPlane/(farPlane-depth*(farPlane-.16));
}
float shadowVisibility(int index, vec3 normal)
{
    vec4 lightClip=uLightViewProjection[index]*vec4(vPosition+normal*.009,1.);
    vec3 p=.5*lightClip.xyz/lightClip.w+.5;
    if(lightClip.w<=0. || any(greaterThan(abs(p-.5),vec3(.5)))) return 0.;
    if(!softShadows) return texture(uShadowMap,vec4(p.xy,float(index),p.z-.00015));
    vec2 texel=1./vec2(textureSize(uShadowMap,0).xy);
    float reference=p.z-(index==3?.00012:.0001);
    float receiver=lightDistance(index,reference);
    float rotation=6.283185*grain(floor(gl_FragCoord.xy));
    vec2 dir=vec2(cos(rotation),sin(rotation));
    mat2 turn=mat2(-.73737,.67549,-.67549,-.73737);
    float sum=0., hits=0.;
    vec2 search=index==3?vec2(7.,14.):vec2(14.);
    for(int i=0;i<12;i++){
        vec2 offset=dir*sqrt((float(i)+.25)/12.)*search;
        float depth=textureLod(rawShadow,vec3(p.xy+offset*texel,float(index)),0.).r;
        float blocker=lightDistance(index,depth);
        if(receiver-blocker>.045){sum+=blocker;hits+=1.;}
        dir=turn*dir;
    }
    float average=hits>0.?sum/hits:receiver;
    float gap=max(0.,receiver-average);
    // Sun angular radius vs. a finite lamp's projected penumbra.
    vec2 radius=index==3 ? vec2(.84,1.78)*gap : vec2(69.*gap/max(average,.16)/receiver);
    radius=clamp(radius,vec2(.95),vec2(11.));
    float visibility=0.;
    int taps=hits==0.?5:20;
    for(int j=0;j<taps;j++){
        vec2 delta=dir*sqrt((float(j)+.25)/float(taps))*radius*texel;
        visibility+=texture(uShadowMap,vec4(p.xy+delta,float(index),reference));
        dir=turn*dir;
    }
    return visibility/float(taps);
}

void main()
{
    vec3 normal = normalize(vNormal);
    vec3 viewDir = normalize(uEye - vPosition);
    vec3 color = structure?finish.rgb:uColor;
    float roughness = structure?surfaceParams.y:uRoughness;
    float emission=structure?max(0.,finish.w):uEmission;
    float metallic=structure?surfaceParams.x:uMetalness;
    bool lab=vPosition.z > -20.65;
    bool spectrum=!lab;
    bool gallery=vPosition.z < -35.68;
    bool core=vPosition.z < -53.5;
    int pathFirst=core?corePath:gallery?prismPath:(spectrum?splitPath:0);
    int pathLast=core?pathCount:gallery?corePath:(spectrum?prismPath:splitPath);
    int mat=structure?int(instanceMaterial+.5):uMaterial;
    bool slab=mat==EPOXY && normal.y>.8;
    bool facade=uOpacity<1. && abs(normal.x)>.99 && abs(vPosition.x-uLeftX)<.08;
    bool rightPane=uOpacity<1. && abs(vPosition.x-5.17)<.05 && uLeftX>1. && vPosition.z > -20.6;
    metal=metallic;
    float cavity=1.;
    float glazingDust=0.;
    if(texturesOn && mat==GLAZING){
        // A narrow accumulation near the sill and sparse wiping traces at hand height.
        vec2 st=vec2(vPosition.z,vPosition.y);
        float sill=1.-smoothstep(.23,.52,st.y);
        float touch=1.-smoothstep(.02,.29,abs(st.y-1.29));
        float marks=texture(baseMap,vec3(st*vec2(.28,1.25),1)).r;
        float flecks=texture(micro,vec3(st*.82,GLAZING)).a;
        glazingDust=(.04*sill+.021*touch)*smoothstep(.16,.36,marks)+.048*flecks*(.2+touch);
    }
    if(texturesOn && mat>PLAIN && mat!=GLAZING && emission==0. && uOpacity==1. && roughness>.11){
        // Profile indices correspond to Material in materials.hpp.
        vec4 spec=profiles[mat];
        bool brushed=mat>=ALUMINIUM && mat<=COPPER;
        bool wall=mat==PLASTER,paint=mat==COATING;
        vec3 ref=abs(dot(normal,objectX))>.85?cross(objectX,abs(objectX.y)>.85?vec3(0,0,1):vec3(0,1,0)):objectX;
        vec3 t=normalize(ref-normal*dot(ref,normal));
        vec3 b=cross(normal,t);
        vec3 local=vPosition-objectOffset;
        vec2 st=vec2(dot(t,local),dot(b,local));
        // Do not seed by position on moving leaves and instrument heads.
        vec2 key=structure && (wall || slab)?objectOffset.xz+objectOffset.y:objectSize.xz+objectSize.y;
        vec2 offset=vec2(grain(key),grain(key+8.37));
        vec2 small=st/spec.z+offset;
        vec4 fine=texture(micro,vec3(small,mat));
        bool tread=mat==TREAD;
        float layer=mat==EPOXY?0.:tread?2.:1.;
        float period=mat==EPOXY?2.85:wall?2.5:tread?.82:1.26;
        vec2 uv=st/period+offset;
        if(brushed) uv=st*vec2(.37,2.8)+offset;
        vec3 coord=vec3(uv,layer);
        vec3 albedo=texture(baseMap,coord).rgb;
        vec3 arm=texture(armMap,coord).rgb;
        vec3 map=texture(normalMap,coord).rgb*2.-1.;
        float base=mat==EPOXY?.056:tread?.035:.236;
        float variation=clamp(dot(albedo,vec3(.25,.6,.15))/base,.31,2.18)-1.;
        float fleck=fine.b-.5;
        float scratch=fine.a;
        float mottling=wall?.28:mat==EPOXY?.27:brushed?.115:mat==RUBBER?.16:.103;
        color*=1.+variation*mottling+fleck*(mat==CLOTH?.64:brushed?.36:.29);
        float spread=arm.g-(mat==EPOXY?.68:tread?.59:.77);
        roughness=spec.x+spread*(wall?.32:.18)+fleck*.28;
        metal=spec.y;
        cavity=mix(1.,arm.r,wall?.74:.43);
        // The second, rotated scale crosses panel boundaries to avoid repeating tiles.
        if(slab || wall){
            vec2 plane=slab?vPosition.xz:vec2(dot(t,vPosition),dot(b,vPosition));
            vec2 large=mat2(.8,.6,-.6,.8)*plane*.137;
            vec3 stain=texture(baseMap,vec3(large,layer)).rgb;
            float cloud=clamp(dot(stain,vec3(.25,.6,.15))/base-1.,-.58,.62);
            color*=1.+.15*cloud+.063*(offset.x-.5);
            roughness+=.095*cloud;
            if(wall){
                float dust=exp(-max(vPosition.y,0.)*3.4);
                color*=1.-.29*dust;
                cavity*=1.-.14*dust;
            }
        }
        if(brushed){
            brushAxis=t;
            brushAmount=mat==ALUMINIUM?.49:mat==STEEL?.34:.26;
            float grainLine=texture(micro,vec3(small*vec2(.27,.59),mat)).b-.5;
            roughness+=.12*grainLine+.18*scratch;
            color*=1.+.11*grainLine+.26*scratch;
        }
        vec3 edgeSlope=vec3(0.);
        if(structure && (paint || brushed || slab || wall)){
            // Distance to the two edges of the current box face, in metres.
            vec3 room=objectSize*.5-abs(local)+abs(normal)*100.;
            float rim=max(0.,min(room.x,min(room.y,room.z)));
            // Roll the shading normal over the last few millimetres of panel.
            // Filter subpixel edges to avoid sparkling at a distance.
            float radius=slab?.006:wall?.005:.003;
            float footprint=max(.0001,fwidth(rim));
            vec3 roll=1.-smoothstep(vec3(0.),vec3(radius+footprint),room);
            edgeSlope=sign(local)*roll*(.55*radius/(radius+footprint));
            float lip=1.-smoothstep(.001,.009,rim);
            float grime=exp(-rim*29.)*(.5+.5*abs(variation));
            color*=1.-.21*grime;
            roughness+=.11*grime;
            if(paint || brushed){
                float worn=lip*smoothstep(.04,.46,variation+fleck*.9);
                color=mix(color,vec3(.48,.49,.50),worn*.48);
                metal=mix(metal,.74,worn);
                roughness=mix(roughness,.28,worn);
            }else{
                color*=1.-.23*lip;
                if(slab) roughness+=gallery?(core?.11:.30):spectrum?.07:0.;
            }
        }
        if(paint || mat==POLYMER){
            color*=1.+.17*scratch;
            if(structure && abs(normal.z)>.99 && objectSize.x<.24 && objectOffset.y>1. && objectOffset.y<1.7){
                vec2 finger=local.xy*vec2(4.8,4.2)+vec2(.47,.31);
                float oil=texture(micro,vec3(finger,GLAZING)).a;
                roughness-=.16*oil;
                color*=1.+.085*oil;
            }
        }
        if(mat==LAMINATE){
            // Satin resin: broad wiping marks modulate gloss, not printed colour.
            float wipe=texture(baseMap,vec3(st*vec2(.36,1.72)+offset,1.)).g;
            roughness=.35+.16*(wipe-.24)+.09*fleck+.16*scratch;
            color=mix(structure?finish.rgb:uColor,color,.46);
        }
        if(mat==EPOXY || mat==LAMINATE) color*=1.-.42*scratch;
        if(mat==CLOTH) color+=vec3(.025,.035,.042)*pow(1.-max(0.,dot(normal,viewDir)),3.);
        roughness=clamp(roughness,.17,.96);
        vec2 slope=map.xy*(wall?.24:slab?.13:tread?.34:brushed?.045:.055)+spec.w*(fine.rg*2.-1.);
        if(mat==LAMINATE) slope*=.42;
        normal=normalize(normal+edgeSlope+t*slope.x+b*slope.y);
    }
    // Low-frequency indoor irradiance and rough reflection, blended by room.
    float analysis=1.-smoothstep(-21.4,-20.1,vPosition.z);
    float darkroom=1.-smoothstep(-36.7,-34.7,vPosition.z);
    float plant=1.-smoothstep(-54.4,-52.3,vPosition.z);
    vec3 room=mix(vec3(.085,.083,.101),vec3(.125,.145,.165),analysis);
    room=mix(room,vec3(.035,.046,.068),darkroom);
    room=mix(room,mix(vec3(.055,.067,.085),vec3(.086,.125,.151),coreCharge),plant);
    float exposure=clamp(.51-.067*(vPosition.x-(spectrum?3.:0.)),.12,.90)*(1.-.95*darkroom);
    vec3 diffuseSky=skyLight(normalize(normal+vec3(-.56,.38,.11)),7.);
    vec3 reflection=reflect(-viewDir,normal);
    vec3 env=skyLight(reflection,1.5+roughness*5.8);
    float grazing=pow(1.-clamp(dot(normal,viewDir),0.,1.),5.);
    vec3 F0=mix(vec3(.04),color,metal);
    vec3 F=F0+(max(vec3(1.-roughness),F0)-F0)*grazing;
    float orientation=.66+.34*(normal.y*.5+.5);
    vec3 lighting=color*room*orientation*(1.-.58*metal);
    if(probeOn){
        lighting+=color*(1.-metal)*diffuseSky*exposure*.29;
        vec3 interiorReflection=room*(.57+.65*max(reflection.y,0.));
        vec3 roughReflection=mix(interiorReflection,env,exposure);
        lighting+=roughReflection*F*(slab?.11:.56);
    }
    lighting*=cavity;
    for (int i = 0; i < uLightCount; ++i) {
        vec3 delta = uLightPositions[i].xyz - vPosition;
        float distanceSquared = max(dot(delta, delta), 0.01);
        if(distanceSquared>=uLightColors[i].w*uLightColors[i].w) continue;
        vec3 lightDir = delta * inversesqrt(distanceSquared);
        float power = uLightPositions[i].w * falloff(distanceSquared, uLightColors[i].w);
        lighting += uLightColors[i].rgb * power * evaluateLight(normal, viewDir, lightDir, color, roughness);
    }


    for (int i = 0; i < uSpotCount; ++i) {
        vec3 toSpot = uSpotPositions[i].xyz - vPosition;
        float distanceSquared = max(dot(toSpot, toSpot), 0.01);
        vec3 lightDir = toSpot * inversesqrt(distanceSquared);
        float cone = smoothstep(uSpotDirections[i].w, uSpotColors[i].w, dot(-lightDir, uSpotDirections[i].xyz));
        float power = cone * uSpotPositions[i].w * falloff(distanceSquared, uSpotRange[i]);
        if (power > 0.0 && dot(normal, lightDir) > 0.0) {
            lighting += uSpotColors[i].rgb * (power * shadowVisibility(i, normalize(vNormal)))
                      * evaluateLight(normal, viewDir, lightDir, color, roughness);
        }
    }
    if(gallery) lighting*=core?vec3(.93,.94,1.):vec3(.58,.68,.92);
    if(gallery && !core) lighting+=color*vec3(.014,.031,.059);
    if(core && vPosition.y>3.) lighting+=color*vec3(.062,.073,.096);
    if(!lab && !gallery){
        lighting+=color*vec3(.075,.104,.136)*clamp(.72-.06*vPosition.x,.1,1.);
    }
    // Limit illumination to the actual ray segments in this room.
    if(abs(vPosition.y-1.44)<1.92 && (spectrum || vPosition.z>-8.4)){
        for(int i=pathFirst;i<pathLast;++i){
            vec3 axis=pathB[i]-pathA[i];
            float t=clamp(dot(vPosition-pathA[i],axis)/max(dot(axis,axis),1e-6),0.,1.);
            vec3 delta=pathA[i]+t*axis-vPosition;
            float d2=dot(delta,delta);
            if(d2>3.5) continue;
            vec3 dir=axis*inversesqrt(max(dot(axis,axis),1e-6));
            float facing=max(0.,-dot(dir,normal));
            float wrap=max(0.,dot(normal,delta)*inversesqrt(d2+.0001));
            float weight=(.034+.966*wrap)*max(0.,1.-d2*.29)/(.14+d2);
            vec3 toEnd=vPosition-pathB[i];
            // A narrow direct hit and a broader spill on cloth and housings.
            float r2=dot(toEnd,toEnd);
            // The full fan deposits its narrow stripe in the volume pass.
            // Keep only soft spill here, avoiding sparse dots on the slit.
            float hit=fan[i]>.5 ? facing*.62*exp(-r2*82.)
                  : facing*(3.2*exp(-r2*710.)+.51*exp(-r2*47.));
            float spill=(1.-smoothstep(.0,.115,dot(toEnd,dir)))
                        *(1.-smoothstep(.0,.18,dot(pathA[i]-vPosition,dir)));
            lighting+=flux[i]*(color*weight*(spectrum?.52:.28)*spill+hit);
            if(metal>.15 && d2>.0001){
                float spec=max(0.,dot(reflection,delta*inversesqrt(d2)));
                lighting+=flux[i]*F*pow(spec,42.)*.36/(.12+d2);
            }
        }
    }
    if(lab){
        float openSky=clamp(.55-.052*vPosition.x,0.,1.);
        lighting+=color*(vec3(.062,.094,.219)*openSky*(.7-.3*normal.x)
                       +vec3(.12,.045,.022)*max(-normal.y,0.));
        if(dot(normal,uSun)>0. && uSun.y>0.)
            lighting+=smoothstep(0.,.09,uSun.y)*vec3(6.4,2.32,.98)*shadowVisibility(3,normalize(vNormal))
                    *evaluateLight(normal,viewDir,uSun,color,roughness);
        vec3 reflected=reflect(-viewDir,normal);
        if(reflected.x<-.01 && !slab && vPosition.z > -8.14){
            vec3 hit=vPosition+reflected*((-7.91-vPosition.x)/reflected.x);
            float edge=min(2.1-abs(hit.y-2.36),8.-abs(hit.z));
            lighting+=mix(vec3(.67,.32,.29),vec3(.14,.19,.48),uNight)*smoothstep(-.5,.55,edge)
                     *(.055+metallic*.38)*(1.-roughness);
        }
    }
    {
        if(slab && uPlanar){
            vec2 uv=gl_FragCoord.xy/uViewportSize+normal.xz*.021;
            float fresnel=pow(1.-clamp(dot(viewDir,normal),0.,1.),4.);
            lighting+=textureLod(uFloor,uv,roughness*5.8).rgb
                     *(.043+.196*fresnel)*(1.-smoothstep(.48,.87,roughness));
            // Approximate near-field occlusion from the actual pedestal footprints.
            float gap=vPosition.z < -8.14 ? 2.-abs(vPosition.x-3.2) : 8.-max(abs(vPosition.x),abs(vPosition.z));
            if(core) gap=min(7.9-abs(vPosition.x-3.2),8.-abs(vPosition.z+61.7));
            else if(gallery) gap=min(7.9-abs(vPosition.x-3.2),7.8-abs(vPosition.z+43.5));
            else if(spectrum) gap=min(7.9-abs(vPosition.x-3.2),6.5-abs(vPosition.z+27.2));
            for(int i=0;i<uBaseCount;i++){
                vec4 base=uBases[i];
                gap=min(gap,length(max(abs(vPosition.xz-base.xy)-base.zw,vec2(0))));
            }
            gap=max(gap,0.);
            float contact=.40*exp(-gap*26.)+.30*exp(-gap*5.4);
            float stepDist=min(distance(vPosition.xz,boots[0]),distance(vPosition.xz,boots[1]));
            contact=max(contact,.76*exp(-38.*stepDist*stepDist)+.16*exp(-5.*stepDist*stepDist));
            lighting*=1.-contact;
        }
        if(lab && uPlanar && uOpacity==1. && uSun.y>0.){
            // Jittered single scattering through the sun's orthographic shadow map.
            vec3 a=(uLightViewProjection[3]*vec4(uEye,1)).xyz*.5+.5;
            vec3 b=(uLightViewProjection[3]*vec4(vPosition,1)).xyz*.5+.5;
            float jitter=grain(gl_FragCoord.xy), scatter=0.;
            for(int i=0;i<12;++i){
                vec3 q=mix(a,b,(float(i)+jitter)/12.);
                scatter+=texture(uShadowMap,vec4(q.xy,3.,q.z));
            }
            float phase=.12+pow(max(0.,dot(-viewDir,uSun)),8.);
            lighting+=smoothstep(0.,.09,uSun.y)*vec3(1.,.48,.24)*phase*scatter*length(uEye-vPosition)*.0011;
        }
    }
    lighting += emission * (structure?finish.rgb:uColor) * (gallery?.85:.94);

    vec3 fromSpot = vPosition - uBeamSpotCenter;
    float planeDistance = dot(fromSpot, uBeamSpotNormal);
    if (abs(planeDistance) < 0.095 && dot(normal, uBeamSpotNormal) > 0.95) {
        float radial = length(fromSpot - planeDistance * uBeamSpotNormal);
        float falloff = exp(-12.0 * radial * radial) * (1.0 - smoothstep(0.34, 0.62, radial));
        lighting += 1.18 * falloff * color * uBeamSpotColor;
    }

    float fog = 1.0 - exp(-0.004 * length(uEye - vPosition));
    lighting = mix(lighting, vec3(0.025, 0.037, 0.055), fog);
    // Stay linear until all transparent surfaces and beams have been blended.

    float opacity = uOpacity;
    if (uOpacity < 1.0) {
        float edge = pow(1.0 - min(1.0,abs(dot(normal, viewDir))), 4.0);
        opacity = min(opacity + 0.30 * edge, 0.8);
    }
    vec3 displayColor = lighting;
    if((facade || rightPane) && uPlanar && uEye.z > -37.){
        vec2 st=gl_FragCoord.xy/uViewportSize;
        float lod=clamp(roughness*9.,0.,2.1);
        displayColor=rightPane?textureLod(uRight,st,lod).rgb:textureLod(uWindow,st,lod).rgb;
        float fresnel=.045+.68*pow(1.-clamp(abs(dot(normal,viewDir)),0.,1.),5.);
        opacity=fresnel+.027+.027*uNight;
        displayColor=mix(displayColor,lighting,.07);
    }
    if(glazingDust>0.){
        opacity+=glazingDust;
        displayColor=mix(displayColor,vec3(.52,.53,.56),glazingDust*1.6);
    }
    if(opticalGlass){
        float edge=pow(1.-clamp(abs(dot(viewDir,normal)),0.,1.),4.);
        vec3 transmission=refract(-viewDir,normal,1./1.56);
        float facet=clamp(.48+.39*normal.x+.18*normal.y,0.,1.);
        vec3 tint=mix(vec3(.04,.14,.29),vec3(.19,.64,.77),facet);
        float streak=pow(clamp(.5+.5*reflection.y,0.,1.),12.);
        vec3 bent=skyLight(transmission,2.);
        if(uPlanar){
            // Short screen-space deflection, with less displacement at the silhouette.
            vec4 projected=uViewProjection*vec4(vPosition+.093*transmission,1.);
            vec2 uv=gl_FragCoord.xy/uViewportSize;
            vec2 shift=clamp(.5*projected.xy/max(.01,projected.w)+.5-uv,vec2(-.026),vec2(.026));
            bent=texture(behindGlass,uv+shift*(1.-edge)).rgb;
        }
        float fresnel=.048+.89*edge;
        displayColor=.14*lighting+.36*tint+mix(bent,skyLight(reflection,1.),fresnel)
                    +streak*vec3(.19,.38,.53)+edge*vec3(.23,.48,.62);
        opacity=.47+.41*edge;
    }
    if(uEye.z > -37. && !gallery && spectrum && uOpacity>.2 && uOpacity<.9 && uPlanar && uLeftX < -4. && uLeftX > -6.){
        float grazing=pow(1.-clamp(abs(dot(normal,viewDir)),0.,1.),5.);
        float fresnel=.045+.955*grazing;
        vec3 reflected=texture(uRight,gl_FragCoord.xy/uViewportSize).rgb;
        opacity=mix(.43,.95,fresnel);
        displayColor=mix(.76*uColor+lighting*.25,reflected,fresnel/opacity);
    }
    if (dot(normal, uMirrorNormal) > 0.999) {
        vec3 reflected = texture(uMirrorTexture, gl_FragCoord.xy / uViewportSize).rgb;
        float silver=mix(.927,.992,grazing);
        displayColor=mix(displayColor,reflected,silver)*vec3(.974,.992,1.);
        // The glass surface catches a small fraction of the incident beam.
        for(int i=pathFirst;i<pathLast;++i){
            vec3 d=vPosition-pathB[i];
            displayColor+=flux[i]*(1.34*exp(-dot(d,d)*960.)+.14*exp(-dot(d,d)*78.));
        }
    }
    // Do not propagate an invalid sample through mirrors and downsampled bloom.
    if(any(isnan(displayColor)) || any(isinf(displayColor))) displayColor=uColor*.12;
    fragColor = vec4(clamp(displayColor,0.,128.), opacity);
}
)";

GLuint compileShader(GLenum type, const char* source)
{
    GLuint shader = glCreateShader(type);
    glShaderSource(shader, 1, &source, nullptr);
    glCompileShader(shader);
    GLint success = GL_FALSE;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
    if (success == GL_TRUE) {
        return shader;
    }
    GLint length = 0;
    glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &length);
    std::string log(std::max(length, 1), '\0');
    glGetShaderInfoLog(shader, length, nullptr, log.data());
    glDeleteShader(shader);
    throw std::runtime_error("Shader compilation failed: " + log);
}

GLuint makeProgram(const char* vertexSource, const char* fragmentSource)
{
    GLuint vertex = compileShader(GL_VERTEX_SHADER, vertexSource);
    GLuint fragment = 0;
    try {
        fragment = compileShader(GL_FRAGMENT_SHADER, fragmentSource);
    } catch (...) {
        glDeleteShader(vertex);
        throw;
    }
    GLuint program = glCreateProgram();
    glAttachShader(program, vertex);
    glAttachShader(program, fragment);
    glLinkProgram(program);
    glDeleteShader(vertex);
    glDeleteShader(fragment);

    GLint success = GL_FALSE;
    glGetProgramiv(program, GL_LINK_STATUS, &success);
    if (success == GL_TRUE) {
        return program;
    }
    GLint length = 0;
    glGetProgramiv(program, GL_INFO_LOG_LENGTH, &length);
    std::string log(std::max(length, 1), '\0');
    glGetProgramInfoLog(program, length, nullptr, log.data());
    glDeleteProgram(program);
    throw std::runtime_error("Shader link failed: " + log);
}

struct BeamInstance {
    glm::vec3 start, end, color;
    float spread, totalReflection;
};

struct Vertex {
    glm::vec3 position;
    glm::vec3 normal;
};

constexpr std::array<glm::vec3, 6> faceNormals = {{
    {1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1},
}};
constexpr std::array<int, 6> quadIndices = {0, 1, 2, 0, 2, 3};

std::array<Vertex, cubeVertexCount> makeCube()
{
    std::array<Vertex, cubeVertexCount> vertices{};
    std::size_t next = 0;
    for (glm::vec3 normal : faceNormals) {
        const glm::vec3 axis = normal.y == 0.0f ? glm::vec3(0, 1, 0) : glm::vec3(0, 0, 1);
        const glm::vec3 tangent = glm::cross(axis, normal) * 0.5f;
        const glm::vec3 bitangent = glm::cross(normal, tangent);
        const glm::vec3 center = normal * 0.5f;
        const std::array<glm::vec3, 4> corners = {
            center - tangent - bitangent, center + tangent - bitangent,
            center + tangent + bitangent, center - tangent + bitangent,
        };
        for (int index : quadIndices) {
            vertices[next++] = {corners[index], normal};
        }
    }
    return vertices;
}

void appendBeveledCube(std::vector<Vertex>& vertices)
{
    constexpr float inset = 0.454f;
    constexpr std::array<float, 6> marks = {-0.5f, -0.477f, -inset, inset, 0.477f, 0.5f};
    for (glm::vec3 normal : faceNormals) {
        const glm::vec3 axis = normal.y == 0.0f ? glm::vec3(0, 1, 0) : glm::vec3(0, 0, 1);
        const glm::vec3 tangent = glm::cross(axis, normal);
        const glm::vec3 bitangent = glm::cross(normal, tangent);
        auto vertex = [&](float u, float v) {
            const glm::vec3 outer = normal * 0.5f + tangent * u + bitangent * v;
            const glm::vec3 inner = glm::clamp(outer, -inset, inset);
            const glm::vec3 bentNormal = glm::normalize(outer - inner);
            return Vertex{inner + bentNormal * (0.5f - inset), bentNormal};
        };
        for (std::size_t y = 1; y < marks.size(); ++y) {
            for (std::size_t x = 1; x < marks.size(); ++x) {
                const std::array<Vertex, 4> quad = {
                    vertex(marks[x - 1], marks[y - 1]), vertex(marks[x], marks[y - 1]),
                    vertex(marks[x], marks[y]), vertex(marks[x - 1], marks[y]),
                };
                for (int index : quadIndices) {
                    vertices.push_back(quad[index]);
                }
            }
        }
    }
}

void appendSphere(std::vector<Vertex>& vertices)
{
    constexpr int longitudeSteps = 16, latitudeSteps = 10;
    auto vertex = [](int longitude, int latitude) {
        float u = glm::two_pi<float>() * longitude / longitudeSteps;
        float v = glm::pi<float>() * latitude / latitudeSteps - glm::half_pi<float>();
        const glm::vec3 normal{glm::cos(u) * glm::cos(v), glm::sin(v), glm::sin(u) * glm::cos(v)};
        return Vertex{0.5f * normal, normal};
    };
    for (int y = 0; y < latitudeSteps; ++y) {
        for (int x = 0; x < longitudeSteps; ++x) {
            const std::array<Vertex, 4> quad = {
                vertex(x, y), vertex(x, y + 1), vertex(x + 1, y + 1), vertex(x + 1, y),
            };
            for (int index : quadIndices) {
                vertices.push_back(quad[index]);
            }
        }
    }
}

// Revolve a chamfered profile about local Y. Each profile edge has its own
// normal so flat end caps stay flat and the barrel is smooth around the axis.
void appendLathe(std::vector<Vertex>& vertices, float bore)
{
    constexpr int slices = 48;
    const float rim=bore>.47f?.495f:.472f;
    const glm::vec2 profile[] = {{bore,-.5f},{rim,-.5f},{.5f,-.43f},
                                 {.5f,.43f},{rim,.5f},{bore,.5f},{bore,-.5f}};
    for (int i=0; i<slices; ++i) {
        for (int j=0; j<(bore>0 ? 6 : 5); ++j) {
            const auto d = profile[j+1]-profile[j];
            for (int k : quadIndices) {
                const float a = glm::two_pi<float>()*(i+(k>=2))/slices;
                const auto p = profile[j+(k==1 || k==2)];
                const glm::vec3 radial(glm::cos(a),0,glm::sin(a));
                vertices.push_back({radial*p.x+glm::vec3(0,p.y,0),
                                    glm::normalize(radial*d.y-glm::vec3(0,d.x,0))});
            }
        }
    }
}

// Conservative sphere test, also valid for reflected and orthographic views.
struct Frustum {
    glm::vec4 planes[6];
    explicit Frustum(const glm::mat4& vp) {
        const auto m=glm::transpose(vp);
        for(int i=0;i<6;++i){
            const auto p=m[3]+(i%2 ? -m[i/2] : m[i/2]);
            planes[i]=p/glm::length(glm::vec3(p));
        }
    }
    bool visible(const Box& b) const {
        const float radius=.5f*glm::length(b.size);
        for(auto p : planes)
            if(glm::dot(p,glm::vec4(b.center,1)) < -radius) return false;
        return true;
    }
};

template <typename Draw>
void drawPlayerParts(const Scene& scene, const Draw& draw)
{
    if (!scene.player) {
        return;
    }
    const auto pose = glm::rotate(glm::translate(glm::mat4(1.0f), scene.player->feet()),
                                  scene.player->yaw, glm::vec3(0, 1, 0));
    visitSuit(*scene.player,[&](const PlayerPart& part){
        draw(glm::rotate(glm::translate(pose,part.center),part.pitch,glm::vec3(1,0,0)),part);
    });
}

glm::mat4 boxPose(const Box& box)
{
    const auto translation = glm::translate(glm::mat4(1.0f), box.center);
    auto pose=glm::rotate(translation, box.yaw, glm::vec3(0, 1, 0));
    if(box.axis==Axis::X) return glm::rotate(pose,-glm::half_pi<float>(),glm::vec3(0,0,1));
    if(box.axis==Axis::Z) return glm::rotate(pose,glm::half_pi<float>(),glm::vec3(1,0,0));
    return pose;
}

glm::vec4 mirrorPlane(const Box& mirror)
{
    const glm::vec3 normal = mirrorNormal(mirror.yaw);
    const glm::vec3 front = mirror.center + normal * (mirror.size.x * 0.5f);
    return {normal, -glm::dot(normal, front)};
}

glm::mat4 reflectionTransform(glm::vec4 plane)
{
    glm::mat4 transform(1.0f);
    for (int column = 0; column < 4; ++column) {
        for (int row = 0; row < 3; ++row) {
            transform[column][row] -= 2.0f * plane[column] * plane[row];
        }
    }
    return transform;
}

bool mirrorVisible(const Box& mirror, glm::vec4 plane, const glm::mat4& viewProjection, glm::vec3 eye)
{
    if (glm::dot(plane, glm::vec4(eye, 1)) <= 0.025f) {
        return false;
    }
    const glm::vec3 normal(plane);
    const auto center = mirror.center + normal * (mirror.size.x * 0.5f);
    const glm::vec3 side(normal.z * mirror.size.z * 0.5f, 0, -normal.x * mirror.size.z * 0.5f);
    const glm::vec3 up(0, mirror.size.y * 0.5f, 0);
    const std::array<glm::vec4, 4> corners = {
        viewProjection * glm::vec4(center + up + side, 1),
        viewProjection * glm::vec4(center + up - side, 1),
        viewProjection * glm::vec4(center - up + side, 1),
        viewProjection * glm::vec4(center - up - side, 1),
    };
    for (int axis = 0; axis < 3; ++axis) {
        for (float sign : {-1.0f, 1.0f}) {
            if (std::all_of(corners.begin(), corners.end(), [&](glm::vec4 corner) {
                return sign * corner[axis] > corner.w;
            })) {
                return false;
            }
        }
    }
    return true;
}

} // namespace

unsigned hudProgram(const char* v,const char* f){return makeProgram(v,f);}

struct Renderer::Lighting {
    float time = 0;
    float night = 0;
    float leftX = 0;
    float coreCharge = 0;
    glm::vec3 sun{};
    int spotCount = 0, beamCount = 0, planeCount = 0;
    int lightCount = 0;
    std::array<glm::mat4, maxSpots> matrices{};
    std::array<glm::vec4, maxSpots> spotPositions{}, spotDirections{}, spotColors{};
    std::array<float, maxSpots> spotRange{};
    std::array<glm::vec4, 18> lightPositions{}, lightColors{};
};

Renderer::Range Renderer::meshRange(const Box& box) const
{
    switch(box.mesh){
    case Mesh::Guide: return guide_;
    case Mesh::Prism: return prism_;
    case Mesh::Cylinder: return cylinder_;
    case Mesh::Ring: return ring_;
    case Mesh::ThinRing: return thinRing_;
    case Mesh::Sphere: return {cubeVertexCount+bevelVertexCount_,sphereVertexCount_};
    case Mesh::Hidden: return {0,0};
    default: return box.bevel ? Range{cubeVertexCount,bevelVertexCount_} : Range{0,cubeVertexCount};
    }
}

Renderer::~Renderer()
{
    glDeleteProgram(textProgram_);
    glDeleteTextures(1,&records_);
    glDeleteTextures(1,&blocks_);
    glDeleteProgram(sky_);
    glDeleteProgram(dust_);
    glDeleteProgram(finish_);
    glDeleteTextures(1,&hdr_);
    glDeleteTextures(1,&refraction_);
    glDeleteTextures(1,&depth_);
    glDeleteTextures(3,maps_.data());
    glDeleteTextures(1,&micro_);
    glDeleteSamplers(1,&rawDepthSampler_);
    glDeleteTextures(1,&environment_);
    glDeleteTextures(1,&display_);
    glDeleteTextures(1,&indirect_);
    glDeleteProgram(indirectProgram_);
    glDeleteFramebuffers(1,&postFbo_);
    glDeleteProgram(aa_);
    glDeleteFramebuffers(1,&hdrFbo_);
    glDeleteTextures(static_cast<GLsizei>(reflectionTextures_.size()), reflectionTextures_.data());
    glDeleteTextures(1, &reflectionDepth_);
    glDeleteFramebuffers(1, &reflectionFramebuffer_);
    glDeleteTextures(1, &shadowMap_);
    glDeleteFramebuffers(1, &shadowFramebuffer_);
    glDeleteBuffers(1, &vertexBuffer_);
    glDeleteVertexArrays(1,&componentVao_);
    glDeleteBuffers(1,&componentBuffer_);
    glDeleteVertexArrays(1, &vertexArray_);
    glDeleteProgram(shadowProgram_);
    glDeleteProgram(beamProgram_);
    glDeleteBuffers(1,&beamBuffer_);
    glDeleteVertexArrays(1,&beamVao_);
    glDeleteProgram(boxProgram_);
}

void Renderer::loadMaterials(const std::filesystem::path& folder)
{
    const char* names[]={"smooth_concrete_floor","grey_plaster","metal_plate"};
    const char* kinds[]={"diff","nor_gl","arm"};
    const auto detail=materials::bake();
    glGenTextures(1,&micro_);
    glBindTexture(GL_TEXTURE_2D_ARRAY,micro_);
    glTexImage3D(GL_TEXTURE_2D_ARRAY,0,GL_RGBA8,materials::resolution,materials::resolution,
                 materials::count,0,GL_RGBA,GL_UNSIGNED_BYTE,detail.data());
    glTexParameteri(GL_TEXTURE_2D_ARRAY,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
    glGenerateMipmap(GL_TEXTURE_2D_ARRAY);
    glGenTextures(3,maps_.data());
    stbi_set_flip_vertically_on_load(true);
    for(int m=0;m<3;++m){
        glBindTexture(GL_TEXTURE_2D_ARRAY,maps_[m]);
        glTexImage3D(GL_TEXTURE_2D_ARRAY,0,m==0?GL_SRGB8:GL_RGB8,1024,1024,3,0,GL_RGB,GL_UNSIGNED_BYTE,nullptr);
        for(int layer=0;layer<3;++layer){
            auto path=folder/(std::string(names[layer])+"_"+kinds[m]+"_1k.jpg");
            std::ifstream file(path,std::ios::binary);
            if(!file) throw std::runtime_error("Missing material: "+path.u8string());
            std::vector<unsigned char> bytes((std::istreambuf_iterator<char>(file)),{});
            int width=0,height=0;
            auto pixels=stbi_load_from_memory(bytes.data(),int(bytes.size()),&width,&height,nullptr,3);
            if(!pixels || width!=1024 || height!=1024){
                stbi_image_free(pixels);
                throw std::runtime_error("Invalid material: "+path.u8string());
            }
            glTexSubImage3D(GL_TEXTURE_2D_ARRAY,0,0,0,layer,width,height,1,GL_RGB,GL_UNSIGNED_BYTE,pixels);
            stbi_image_free(pixels);
        }
        glTexParameteri(GL_TEXTURE_2D_ARRAY,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
        glGenerateMipmap(GL_TEXTURE_2D_ARRAY);
    }
    glBindTexture(GL_TEXTURE_2D_ARRAY,0);
}

void Renderer::initialize(const std::filesystem::path& materials)
{
    loadMaterials(materials);
    std::ifstream stream(materials.parent_path()/"records.png",std::ios::binary);
    std::vector<unsigned char> bytes((std::istreambuf_iterator<char>(stream)),{});
    int w=0,h=0;
    auto data=stbi_load_from_memory(bytes.data(),int(bytes.size()),&w,&h,nullptr,4);
    if(!data) throw std::runtime_error("Missing or invalid assets/records.png");
    glGenTextures(1,&records_);
    glBindTexture(GL_TEXTURE_2D,records_);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,w,h,0,GL_RGBA,GL_UNSIGNED_BYTE,data);
    stbi_image_free(data);
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
    textProgram_=makeProgram(dusk::fullscreen,R"(#version 330 core
in vec2 uv;
out vec4 frag;
uniform sampler2D sheet;
uniform vec2 size;
uniform float row, opacity, cinema, cut;
void main(){
    float s=min(size.x/1710.,size.y/1080.);
    vec2 p=(uv-vec2(.5,.136))*size/s/vec2(1536.,180.)+.5;
    vec4 ink=texture(sheet,vec2(p.x,(p.y+10.-row)/11.));
    if(any(lessThan(p,vec2(0))) || any(greaterThan(p,vec2(1)))) ink=vec4(0);
    float bar=cinema*(1.-step(.054,min(uv.y,1.-uv.y)));
    float shade=(1.-smoothstep(.07,.31,uv.y))*.79*opacity;
    float a=max(max(shade,bar),cut);
    float t=ink.a*opacity*(1.-cut);
    frag=vec4(mix(vec3(.009,.016,.032)*a,ink.rgb,t),a+(1.-a)*t);
}
)");
    glGenSamplers(1,&rawDepthSampler_);
    glSamplerParameteri(rawDepthSampler_,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
    glSamplerParameteri(rawDepthSampler_,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
    glSamplerParameteri(rawDepthSampler_,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
    glSamplerParameteri(rawDepthSampler_,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    glGenFramebuffers(1,&postFbo_);
    glGenTextures(1,&display_);
    glGenTextures(1,&indirect_);
    indirectProgram_=makeProgram(dusk::fullscreen,dusk::indirectPass);
    glGenTextures(1,&environment_);
    glBindTexture(GL_TEXTURE_2D,environment_);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA16F,512,256,0,GL_RGBA,GL_FLOAT,nullptr);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
    glBindTexture(GL_TEXTURE_2D,0);
    aa_=makeProgram(dusk::fullscreen,dusk::fxaa);
    sky_ = makeProgram(dusk::fullscreen,dusk::sky);
    auto blocks=harbor::build();
    glGenTextures(1,&blocks_);
    glActiveTexture(GL_TEXTURE12);
    glBindTexture(GL_TEXTURE_2D,blocks_);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA32F,harbor::side*harbor::stride,harbor::side,0,GL_RGBA,GL_FLOAT,blocks.data());
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
    glUseProgram(sky_);
    glUniform1i(glGetUniformLocation(sky_,"blocks"),12);
    glActiveTexture(GL_TEXTURE0);
    dust_ = makeProgram(dusk::motes,dusk::dust);
    finish_ = makeProgram(dusk::fullscreen,dusk::finalPass);
    glGenFramebuffers(1,&hdrFbo_);
    glGenTextures(1,&hdr_);
    glGenTextures(1,&refraction_);
    glGenTextures(1,&depth_);
    boxProgram_ = makeProgram(boxVertex, boxFragment);
    glUseProgram(boxProgram_);
    static_assert(materials::count==14 && sizeof(materials::Profile)==4*sizeof(float));
    glUniform4fv(glGetUniformLocation(boxProgram_,"profiles[0]"),materials::count,&materials::library[0].roughness);
    glUniform1i(glGetUniformLocation(boxProgram_,"micro"),13);
    beamProgram_ = makeProgram(volume::vertex, volume::fragment);
    shadowProgram_ = makeProgram(shadowVertex, shadowFragment);
    auto boxUniform = [&](const char* name) { return glGetUniformLocation(boxProgram_, name); };
    auto beamUniform = [&](const char* name) { return glGetUniformLocation(beamProgram_, name); };
    boxUniforms_ = {boxUniform("uModel"), boxUniform("uNormalMatrix"), boxUniform("uViewProjection"),
                    boxUniform("uEye"), boxUniform("uColor"), boxUniform("uEmission"), boxUniform("uMaterial"),
                    boxUniform("uOpacity"), boxUniform("uRoughness"), boxUniform("uMetalness"),
                    boxUniform("uLightCount"), boxUniform("uLightPositions[0]"), boxUniform("uLightColors[0]"),
                    boxUniform("uShadowMap"), boxUniform("uSpotCount"), boxUniform("uLightViewProjection[0]"),
                    boxUniform("uSpotPositions[0]"), boxUniform("uSpotDirections[0]"), boxUniform("uSpotColors[0]"),
                    boxUniform("uSpotRange[0]"),
                    boxUniform("uBeamSpotCenter"), boxUniform("uBeamSpotNormal"), boxUniform("uBeamSpotColor"),
                    boxUniform("uClipPlane"), boxUniform("uMirrorTexture"), boxUniform("uMirrorNormal"),
                    boxUniform("uViewportSize")};
    beamUniforms_ = {beamUniform("vp"),beamUniform("plane"),beamUniform("inverseVP"),
                     beamUniform("eye"),beamUniform("opaque"),beamUniform("time")};
    shadowUniforms_ = {glGetUniformLocation(shadowProgram_, "uModel"),
                       glGetUniformLocation(shadowProgram_, "uLightViewProjection")};

    const auto cube = makeCube();
    std::vector<Vertex> vertices(cube.begin(), cube.end());
    appendBeveledCube(vertices);
    bevelVertexCount_ = static_cast<int>(vertices.size()) - cubeVertexCount;
    appendSphere(vertices);
    sphereVertexCount_ = static_cast<int>(vertices.size()) - cubeVertexCount - bevelVertexCount_;
    auto lathe = [&](float bore){
        int start=static_cast<int>(vertices.size());
        appendLathe(vertices,bore);
        return Range{start,static_cast<int>(vertices.size())-start};
    };
    cylinder_=lathe(0);
    ring_=lathe(.423f);
    thinRing_=lathe(.488f);
    // Same supporting planes as the optical tracer, rotated by boxPose.
    prism_.first=static_cast<int>(vertices.size());
    const glm::vec3 halfHeight(0,.5f,0);
    glm::vec3 corner[3];
    for(int i=0;i<3;++i) corner[i]=-2.f*lab::prismRadius*lab::prismNormal(i,0);
    for(int i=0;i<3;++i){
        auto a=corner[(i+1)%3],b=corner[(i+2)%3];
        glm::vec3 side[]={a-halfHeight,b-halfHeight,b+halfHeight,a+halfHeight};
        for(int k : quadIndices) vertices.push_back({side[k],lab::prismNormal(i,0)});
    }
    for(int i=0;i<3;++i) vertices.push_back({corner[i]+halfHeight,{0,1,0}});
    for(int i=2;i>=0;--i) vertices.push_back({corner[i]-halfHeight,{0,-1,0}});
    prism_.count=static_cast<int>(vertices.size())-prism_.first;
    guide_.first=static_cast<int>(vertices.size());
    const auto& corners=lab::guideCorners;
    for(int i=0;i<3;++i){
        auto a=corners[i],b=corners[(i+1)%3],e=b-a;
        glm::vec3 normal=glm::normalize(glm::vec3(-e.z,0,e.x));
        glm::vec3 side[]={a-halfHeight,b-halfHeight,b+halfHeight,a+halfHeight};
        for(int k : quadIndices) vertices.push_back({side[k],normal});
    }
    for(int i=0;i<3;++i) vertices.push_back({corners[i]+halfHeight,{0,1,0}});
    for(int i=2;i>=0;--i) vertices.push_back({corners[i]-halfHeight,{0,-1,0}});
    guide_.count=static_cast<int>(vertices.size())-guide_.first;
    glGenVertexArrays(1, &vertexArray_);
    glGenBuffers(1, &vertexBuffer_);
    glBindVertexArray(vertexArray_);
    glBindBuffer(GL_ARRAY_BUFFER, vertexBuffer_);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(vertices.size() * sizeof(Vertex)), vertices.data(), GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex),
                          reinterpret_cast<void*>(offsetof(Vertex, position)));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex),
                          reinterpret_cast<void*>(offsetof(Vertex, normal)));
    glBindVertexArray(0);

    glGenVertexArrays(1,&componentVao_);
    glBindVertexArray(componentVao_);
    glBindBuffer(GL_ARRAY_BUFFER,vertexBuffer_);
    for(unsigned i=0;i<2;++i){
        glEnableVertexAttribArray(i);
        glVertexAttribPointer(i,3,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<void*>(i*sizeof(glm::vec3)));
    }
    glGenBuffers(1,&componentBuffer_);
    glBindBuffer(GL_ARRAY_BUFFER,componentBuffer_);
    for(unsigned i=0;i<3;++i){
        glEnableVertexAttribArray(i+2);
        glVertexAttribPointer(i+2,4,GL_FLOAT,GL_FALSE,sizeof(Component),reinterpret_cast<void*>(i*sizeof(glm::vec4)));
        glVertexAttribDivisor(i+2,1);
    }

    glEnableVertexAttribArray(5);
    glVertexAttribPointer(5,1,GL_FLOAT,GL_FALSE,sizeof(Component),reinterpret_cast<void*>(offsetof(Component,material)));
    glVertexAttribDivisor(5,1);

    // Reuse the unit cube for all rays. The per-instance data is shared
    // across the main camera, mirrors, windows and floor reflections.
    glBindBuffer(GL_ARRAY_BUFFER,vertexBuffer_);
    glGenVertexArrays(1,&beamVao_);
    glBindVertexArray(beamVao_);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,sizeof(Vertex),nullptr);
    glGenBuffers(1,&beamBuffer_);
    glBindBuffer(GL_ARRAY_BUFFER,beamBuffer_);
    auto attribute=[](GLuint location,int width,std::size_t offset){
        glEnableVertexAttribArray(location);
        glVertexAttribPointer(location,width,GL_FLOAT,GL_FALSE,sizeof(BeamInstance),
                              reinterpret_cast<void*>(offset));
        glVertexAttribDivisor(location,1);
    };
    attribute(1,3,offsetof(BeamInstance,start));
    attribute(2,3,offsetof(BeamInstance,end));
    attribute(3,3,offsetof(BeamInstance,color));
    attribute(4,1,offsetof(BeamInstance,spread));
    attribute(5,1,offsetof(BeamInstance,totalReflection));
    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER,0);

    glGenTextures(1, &shadowMap_);
    glBindTexture(GL_TEXTURE_2D_ARRAY, shadowMap_);
    glTexImage3D(GL_TEXTURE_2D_ARRAY, 0, GL_DEPTH_COMPONENT24, shadowSize, shadowSize, maxSpots,
                 0, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, nullptr);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);
    constexpr GLfloat border[] = {1, 1, 1, 1};
    glTexParameterfv(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_BORDER_COLOR, border);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_COMPARE_FUNC, GL_LEQUAL);
    glBindTexture(GL_TEXTURE_2D_ARRAY, 0);

    glGenFramebuffers(1, &shadowFramebuffer_);
    glBindFramebuffer(GL_FRAMEBUFFER, shadowFramebuffer_);
    glFramebufferTextureLayer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, shadowMap_, 0, 0);
    glDrawBuffer(GL_NONE);
    glReadBuffer(GL_NONE);
    const GLenum status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    if (status != GL_FRAMEBUFFER_COMPLETE) {
        throw std::runtime_error("Could not create the shadow map framebuffer: " + std::to_string(status));
    }
    glGenFramebuffers(1, &reflectionFramebuffer_);
    glGenTextures(1, &reflectionDepth_);
    glGenTextures(static_cast<GLsizei>(reflectionTextures_.size()), reflectionTextures_.data());
}

void Renderer::resizeHDR(int width, int height)
{
    if (width == hdrWidth_ && height == hdrHeight_) return;
    glBindTexture(GL_TEXTURE_2D,hdr_);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA16F,width,height,0,GL_RGBA,GL_FLOAT,nullptr);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    glBindTexture(GL_TEXTURE_2D,refraction_);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA16F,width,height,0,GL_RGBA,GL_FLOAT,nullptr);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    glBindTexture(GL_TEXTURE_2D,indirect_);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA16F,(width+1)/2,(height+1)/2,0,GL_RGBA,GL_FLOAT,nullptr);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
    glBindTexture(GL_TEXTURE_2D,display_);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,width,height,0,GL_RGBA,GL_UNSIGNED_BYTE,nullptr);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    glBindTexture(GL_TEXTURE_2D,depth_);
    glTexImage2D(GL_TEXTURE_2D,0,GL_DEPTH_COMPONENT24,width,height,0,GL_DEPTH_COMPONENT,GL_UNSIGNED_INT,nullptr);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    glBindTexture(GL_TEXTURE_2D,0);
    glBindFramebuffer(GL_FRAMEBUFFER,hdrFbo_);
    glFramebufferTexture2D(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,GL_TEXTURE_2D,depth_,0);
    glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,hdr_,0);
    if(glCheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE)
        throw std::runtime_error("HDR buffer incomplete");
    hdrWidth_=width;
    hdrHeight_=height;
}

void Renderer::resizeReflectionTargets(int width, int height)
{
    if (reflectionWidth_ == width && reflectionHeight_ == height) {
        return;
    }
    glActiveTexture(GL_TEXTURE1);
    for (GLuint texture : reflectionTextures_) {
        glBindTexture(GL_TEXTURE_2D, texture);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    }
    glBindTexture(GL_TEXTURE_2D, 0);
    glActiveTexture(GL_TEXTURE0);
    glBindFramebuffer(GL_FRAMEBUFFER, reflectionFramebuffer_);
    glBindTexture(GL_TEXTURE_2D,reflectionDepth_);
    glTexImage2D(GL_TEXTURE_2D,0,GL_DEPTH_COMPONENT24,width,height,0,GL_DEPTH_COMPONENT,GL_UNSIGNED_INT,nullptr);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
    glBindTexture(GL_TEXTURE_2D,0);
    glFramebufferTexture2D(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,GL_TEXTURE_2D,reflectionDepth_,0);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, reflectionTextures_[0], 0);
    const GLenum status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    if (status != GL_FRAMEBUFFER_COMPLETE) {
        throw std::runtime_error("Could not create the mirror framebuffer: " + std::to_string(status));
    }
    reflectionWidth_ = width;
    reflectionHeight_ = height;
}

void Renderer::drawStructure(const Scene& scene,const glm::mat4& vp,GLuint program) const
{
    const Frustum bounds(vp);
    std::vector<Component> visible;
    visible.reserve(scene.structure.size());
    for(const auto& item:scene.structure){
        const glm::vec3 center(item.centerMetal), half=glm::vec3(item.sizeRoughness)*.5f;
        bool outside=false;
        for(auto p:bounds.planes){
            if(glm::dot(p,glm::vec4(center,1))+glm::dot(glm::abs(glm::vec3(p)),half)<0){
                outside=true;
                break;
            }
        }
        if(!outside) visible.push_back(item);
    }
    if(visible.empty()) return;
    glBindVertexArray(componentVao_);
    glBindBuffer(GL_ARRAY_BUFFER,componentBuffer_);
    glBufferData(GL_ARRAY_BUFFER,visible.size()*sizeof(Component),visible.data(),GL_STREAM_DRAW);
    GLint toggle=glGetUniformLocation(program,"structure");
    glUniform1i(toggle,1);
    glDrawArraysInstanced(GL_TRIANGLES,0,cubeVertexCount,GLsizei(visible.size()));
    glUniform1i(toggle,0);
    glBindVertexArray(vertexArray_);
}

void Renderer::drawShadowMap(const Scene& scene, const glm::mat4& lightViewProjection,
                             int layer) const
{
    glBindFramebuffer(GL_FRAMEBUFFER, shadowFramebuffer_);
    glFramebufferTextureLayer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, shadowMap_, 0, layer);
    glViewport(0, 0, shadowSize, shadowSize);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
    glClear(GL_DEPTH_BUFFER_BIT);
    glUseProgram(shadowProgram_);
    glBindVertexArray(vertexArray_);
    glUniformMatrix4fv(shadowUniforms_.lightViewProjection, 1, GL_FALSE, glm::value_ptr(lightViewProjection));
    drawStructure(scene,lightViewProjection,shadowProgram_);
    const Frustum bounds(lightViewProjection);
    for (auto list : {&scene.boxes,&scene.details}) for (const Box& box : *list) {
        if (box.opacity < 1.0f || box.mesh==Mesh::Hidden || !bounds.visible(box)) {
            continue;
        }
        const auto model = glm::scale(boxPose(box), box.size);
        glUniformMatrix4fv(shadowUniforms_.model, 1, GL_FALSE, glm::value_ptr(model));
        const auto range=meshRange(box);
        glDrawArrays(GL_TRIANGLES,range.first,range.count);
    }
    drawPlayerParts(scene, [&](const glm::mat4& pose, const PlayerPart& part) {
        const auto model = glm::scale(pose, part.size);
        glUniformMatrix4fv(shadowUniforms_.model, 1, GL_FALSE, glm::value_ptr(model));
        glDrawArrays(GL_TRIANGLES, cubeVertexCount + bevelVertexCount_, sphereVertexCount_);
    });
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void Renderer::draw(const Scene& scene, const glm::mat4& viewProjection,
                    glm::vec3 eye, int width, int height, float time)
{
    Lighting lighting;
    std::vector<BeamInstance> instances;
    instances.reserve(scene.beams.size());
    for(const auto& beam:scene.beams){
        if(glm::distance(beam.start,beam.end)<.0001f) continue;
        instances.push_back({beam.start,beam.end,beam.color,beam.selected?-2.f:beam.inGlass?-1.f:beam.divergence,
                             beam.totalReflection?1.f:0.f});
    }
    lighting.beamCount=static_cast<int>(instances.size());
    glBindBuffer(GL_ARRAY_BUFFER,beamBuffer_);
    glBufferData(GL_ARRAY_BUFFER,instances.size()*sizeof(BeamInstance),instances.data(),GL_STREAM_DRAW);
    glBindBuffer(GL_ARRAY_BUFFER,0);
    lighting.time=time;
    lighting.coreCharge=scene.charge;
    const float progress=scene.powerTime/lab::sunsetDuration;
    lighting.night=glm::smoothstep(0.f,1.f,progress);
    lighting.sun=glm::normalize(glm::vec3(-1,.172f-.33f*progress,-.47f));
    lighting.leftX=eye.z > -8.4f ? -7.91f : (eye.z > lab::filterEntranceZ ? 1.23f : -4.73f);
    lighting.planeCount=eye.z < -37.f ? 1 : (lighting.leftX>-6.f ? 3 : 2);
    const glm::vec3 center(0,1,-6);
    lighting.matrices[3]=glm::ortho(-17.f,17.f,-8.f,8.f,1.f,60.f)
        *glm::lookAt(center+lighting.sun*30.f,center,glm::vec3(0,1,0));
    drawShadowMap(scene,lighting.matrices[3],3);
    // Reserve the last shadow layer for the sun. Rooms are arranged along Z.
    std::vector<const SpotLight*> spots;
    for(const auto& light:scene.spotLights) spots.push_back(&light);
    std::stable_sort(spots.begin(),spots.end(),[eye](auto a,auto b){
        return std::abs(a->target.z-eye.z)<std::abs(b->target.z-eye.z);
    });
    lighting.spotCount=std::min(int(spots.size()),maxSpots-1);
    for (int i = 0; i < lighting.spotCount; ++i) {
        const SpotLight& spot = *spots[i];
        const auto projection = glm::perspective(spot.outerAngle * 2.0f, 1.0f, 0.16f, spot.source.range);
        const auto view = glm::lookAt(spot.source.position, spot.target, glm::vec3(0, 1, 0));
        lighting.matrices[i] = projection * view;
        float fade=spots.size()>maxSpots-1 ?
            glm::smoothstep(0.f,2.f,std::abs(spots[maxSpots-1]->target.z-eye.z)-std::abs(spot.target.z-eye.z)):1.f;
        lighting.spotPositions[i]={spot.source.position,spot.source.strength*fade};
        lighting.spotDirections[i] = {glm::normalize(spot.target - spot.source.position), glm::cos(spot.outerAngle)};
        lighting.spotColors[i] = {spot.source.color, glm::cos(spot.innerAngle)};
        lighting.spotRange[i] = spot.source.range;
        if(fade>0.f) drawShadowMap(scene, lighting.matrices[i], i);
    }
    lighting.lightCount = static_cast<int>(std::min(scene.lights.size(), lighting.lightPositions.size()));
    for (int i = 0; i < lighting.lightCount; ++i) {
        lighting.lightPositions[i] = {scene.lights[i].position, scene.lights[i].strength};
        lighting.lightColors[i] = {scene.lights[i].color, scene.lights[i].range};
    }

    // Cache the low-frequency exterior probe while the real sky and waterfront animate each view.
    if(probeTime_<0.f || time<probeTime_ || time-probeTime_>=.16f ||
       glm::distance(eye,probeEye_)>2.5f || std::abs(lighting.night-probeNight_)>.018f ||
       std::abs(grid-probeGrid_)>.045f){
        probeEye_=eye;
        probeTime_=time;
        probeNight_=lighting.night;
        probeGrid_=grid;
        glBindFramebuffer(GL_FRAMEBUFFER,postFbo_);
        glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,environment_,0);
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_CULL_FACE);
        glViewport(0,0,512,256);
        glBindVertexArray(vertexArray_);
        glUseProgram(sky_);
        glUniform1f(glGetUniformLocation(sky_,"grid"),grid);
        glUniform1i(glGetUniformLocation(sky_,"probe"),1);
        glUniform1f(glGetUniformLocation(sky_,"night"),lighting.night);
        glUniform1f(glGetUniformLocation(sky_,"time"),time);
        glUniform3fv(glGetUniformLocation(sky_,"eye"),1,glm::value_ptr(eye));
        glUniform3fv(glGetUniformLocation(sky_,"sun"),1,glm::value_ptr(lighting.sun));
        glDrawArrays(GL_TRIANGLES,0,3);
        glUniform1i(glGetUniformLocation(sky_,"probe"),0);
        glBindTexture(GL_TEXTURE_2D,environment_);
        glGenerateMipmap(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D,0);
    }

    MirrorFaces faces{};
    std::size_t mirrorCount = 0;
    for (const Box& box : scene.boxes) {
        if (box.surface != Surface::Mirror || mirrorCount == faces.size()) {
            continue;
        }
        if((eye.z < -52.f)!=(box.center.z < -52.f)) continue;
        const glm::vec4 plane = mirrorPlane(box);
        if (!mirrorVisible(box, plane, viewProjection, eye)) {
            continue;
        }

        resizeReflectionTargets(std::max(width * 3 / 4, 1), std::max(height * 3 / 4, 1));
        glBindFramebuffer(GL_FRAMEBUFFER, reflectionFramebuffer_);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D,
                               reflectionTextures_[mirrorCount], 0);

        // A reflection reverses handedness, while the world-space clip plane removes the far side.
        const glm::mat4 reflection = reflectionTransform(plane);
        const auto reflectedEye = glm::vec3(reflection * glm::vec4(eye, 1));
        const glm::vec4 clip = plane - glm::vec4(0, 0, 0, 0.002f);
        drawView(scene, lighting, viewProjection * reflection, reflectedEye,
                 reflectionWidth_, reflectionHeight_, {}, clip);
        faces[mirrorCount++] = &box;
    }
    // Single-bounce reflections for the polished floor and facade.
    {
        resizeReflectionTargets(std::max(width*3/4,1),std::max(height*3/4,1));
        const glm::vec4 filterPlane=eye.x>3.12f ? glm::vec4(1,0,0,-3.145f) : glm::vec4(-1,0,0,3.095f);
        const glm::vec4 planes[]={{0,1,0,0},{1,0,0,-lighting.leftX},
            lighting.leftX>1.f ? glm::vec4(-1,0,0,5.17f) : filterPlane};
        for(int i=0;i<lighting.planeCount;++i){
            const GLuint target=reflectionTextures_[mirrorTargetCount+i];
            glBindFramebuffer(GL_FRAMEBUFFER,reflectionFramebuffer_);
            glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,target,0);
            auto transform=reflectionTransform(planes[i]);
            drawView(scene,lighting,viewProjection*transform,glm::vec3(transform*glm::vec4(eye,1)),
                     reflectionWidth_,reflectionHeight_,{},planes[i]-glm::vec4(0,0,0,.003f));
            {
                glBindTexture(GL_TEXTURE_2D,target);
                glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
                glGenerateMipmap(GL_TEXTURE_2D);
                glBindTexture(GL_TEXTURE_2D,0);
            }
        }
    }
    resizeHDR(width,height);
    glBindFramebuffer(GL_FRAMEBUFFER,hdrFbo_);
    drawView(scene, lighting, viewProjection, eye, width, height, faces);
    glBindFramebuffer(GL_FRAMEBUFFER,postFbo_);
    glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,display_,0);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D,depth_);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D,hdr_);
    glGenerateMipmap(GL_TEXTURE_2D);
    glDisable(GL_DEPTH_TEST);
    const auto inverseVP=glm::inverse(viewProjection);
    glBindVertexArray(vertexArray_);
    if(effects[1]){
        glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,indirect_,0);
        glViewport(0,0,(width+1)/2,(height+1)/2);
        glUseProgram(indirectProgram_);
        glUniform1i(glGetUniformLocation(indirectProgram_,"depthTex"),1);
        glUniformMatrix4fv(glGetUniformLocation(indirectProgram_,"inverseVP"),1,GL_FALSE,glm::value_ptr(inverseVP));
        glDrawArrays(GL_TRIANGLES,0,3);
    }
    glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,display_,0);
    glViewport(0,0,width,height);
    glActiveTexture(GL_TEXTURE2);
    glBindTexture(GL_TEXTURE_2D,indirect_);
    glActiveTexture(GL_TEXTURE0);
    glUseProgram(finish_);
    glUniform1i(glGetUniformLocation(finish_,"indirect"),2);
    glUniform1i(glGetUniformLocation(finish_,"aoOn"),effects[1]);
    glUniform1i(glGetUniformLocation(finish_,"depthTex"),1);
    glUniformMatrix4fv(glGetUniformLocation(finish_,"inverseVP"),1,GL_FALSE,glm::value_ptr(inverseVP));
    glUniform1f(glGetUniformLocation(finish_,"night"),lighting.night);
    glBindVertexArray(vertexArray_);
    glDrawArrays(GL_TRIANGLES,0,3);
    glBindFramebuffer(GL_FRAMEBUFFER,0);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D,0);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D,display_);
    glUseProgram(aa_);
    glUniform1i(glGetUniformLocation(aa_,"aaOn"),effects[4]);
    glBindVertexArray(vertexArray_);
    glDrawArrays(GL_TRIANGLES,0,3);
    glBindVertexArray(0);
    glBindTexture(GL_TEXTURE_2D,0);
}

void Renderer::caption(int w,int h,int index,float opacity,bool cinema,float cut){
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE,GL_ONE_MINUS_SRC_ALPHA);
    glUseProgram(textProgram_);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D,records_);
    glUniform2f(glGetUniformLocation(textProgram_,"size"),float(w),float(h));
    glUniform1f(glGetUniformLocation(textProgram_,"row"),float(index));
    glUniform1f(glGetUniformLocation(textProgram_,"opacity"),opacity);
    glUniform1f(glGetUniformLocation(textProgram_,"cinema"),cinema?1.f:0.f);
    glUniform1f(glGetUniformLocation(textProgram_,"cut"),cut);
    glBindVertexArray(vertexArray_);
    glDrawArrays(GL_TRIANGLES,0,3);
    glBindVertexArray(0);
    glBindTexture(GL_TEXTURE_2D,0);
    glDisable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
}

void Renderer::drawView(const Scene& scene, const Lighting& lighting, const glm::mat4& viewProjection,
                         glm::vec3 eye, int width, int height, const MirrorFaces& mirrorFaces,
                         std::optional<glm::vec4> clipPlane) const
{
    const glm::vec4 clip = clipPlane.value_or(glm::vec4(0));
    if (clipPlane) {
        glEnable(GL_CLIP_DISTANCE0);
        glFrontFace(GL_CW);
    }
    glViewport(0, 0, width, height);
    glClearColor(0.07f, 0.10f, 0.13f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
    const auto bindPath = [&](GLuint program) {
        glUseProgram(program);
        // Full-resolution rays drive volume rendering. Integrate indirect
        // surface lighting and dust on a coarser grid spanning the whole fan.
        std::array<glm::vec3,64> start{}, end{}, flux{};
        std::array<float,64> fan{};
        int count=0,corePath=0;
        for(size_t index=0;index<scene.beams.size();++index){
            const auto& beam=scene.beams[index];
            if(index<scene.coreStart && count>=39) continue;
            if(index>=scene.coreStart && beam.nm && !beam.selected && (beam.nm-386)%28!=0) continue;
            if(beam.selected){
                if(beam.inGlass || (beam.nm-380)%6!=4) continue;
            }else if(beam.nm && (beam.inGlass || (beam.nm-386)%14!=0)) continue;
            if(count>=int(start.size())) break;
            if(index<scene.coreStart) ++corePath;
            fan[count]=beam.divergence>0.f?1.f:0.f;
            start[count]=beam.start;
            end[count]=beam.end;
            flux[count++]=beam.color*(beam.selected?.34f:beam.nm?.18f:1.f);
        }
        if(program==boxProgram_) glUniform1fv(glGetUniformLocation(program,"fan[0]"),count,fan.data());
        glUniform1i(glGetUniformLocation(program,"corePath"),corePath);
        glUniform1i(glGetUniformLocation(program,"pathCount"),count);
        glUniform1i(glGetUniformLocation(program,"splitPath"),int(scene.spectrumStart));
        glUniform1i(glGetUniformLocation(program,"prismPath"),int(scene.prismStart));
        glUniform3fv(glGetUniformLocation(program,"pathA[0]"),count,glm::value_ptr(start[0]));
        glUniform3fv(glGetUniformLocation(program,"pathB[0]"),count,glm::value_ptr(end[0]));
        glUniform3fv(glGetUniformLocation(program,"flux[0]"),count,glm::value_ptr(flux[0]));
    };
    bindPath(boxProgram_);
    std::array<glm::vec2,2> feet{{{100,100},{100,100}}};
    if(scene.player){
        const auto& player=*scene.player;
        size_t index=0;
        visitSuit(player,[&](const PlayerPart& part){
            if(!part.lowerBody || part.center.y>.12f || index>=feet.size()) return;
            auto p=player.feet()+glm::vec3(glm::rotate(glm::mat4(1),player.yaw,glm::vec3(0,1,0))
                                          *glm::vec4(part.center,0));
            feet[index++]={p.x,p.z};
        });
    }
    glUniform2fv(glGetUniformLocation(boxProgram_,"boots[0]"),2,glm::value_ptr(feet[0]));
    glUniform1i(glGetUniformLocation(boxProgram_,"texturesOn"),effects[0]);
    glUniform1i(glGetUniformLocation(boxProgram_,"softShadows"),effects[2]);
    glUniform1i(glGetUniformLocation(boxProgram_,"probeOn"),effects[3]);
    glUniform1f(glGetUniformLocation(boxProgram_,"coreCharge"),lighting.coreCharge);
    glActiveTexture(GL_TEXTURE13);
    glBindTexture(GL_TEXTURE_2D_ARRAY,micro_);
    const char* mapNames[]={"baseMap","normalMap","armMap"};
    for(int i=0;i<3;++i){
        glActiveTexture(GL_TEXTURE5+i);
        glBindTexture(GL_TEXTURE_2D_ARRAY,maps_[i]);
        glUniform1i(glGetUniformLocation(boxProgram_,mapNames[i]),5+i);
    }
    glActiveTexture(GL_TEXTURE8);
    glBindTexture(GL_TEXTURE_2D_ARRAY,shadowMap_);
    glBindSampler(8,rawDepthSampler_);
    glUniform1i(glGetUniformLocation(boxProgram_,"rawShadow"),8);
    glActiveTexture(GL_TEXTURE9);
    glBindTexture(GL_TEXTURE_2D,environment_);
    glUniform1i(glGetUniformLocation(boxProgram_,"environment"),9);
    glActiveTexture(GL_TEXTURE0);
    glBindVertexArray(vertexArray_);

    glUniformMatrix4fv(boxUniforms_.viewProjection, 1, GL_FALSE, glm::value_ptr(viewProjection));
    glUniform3fv(boxUniforms_.eye, 1, glm::value_ptr(eye));
    glUniform4fv(boxUniforms_.clipPlane, 1, glm::value_ptr(clip));
    glUniform2f(boxUniforms_.viewportSize, static_cast<float>(width), static_cast<float>(height));
    glUniform1i(boxUniforms_.mirrorTexture, 1);
    glUniform1i(glGetUniformLocation(boxProgram_,"behindGlass"),11);
    const bool planar=!clipPlane;
    glUniform3fv(glGetUniformLocation(boxProgram_,"uSun"),1,glm::value_ptr(lighting.sun));
    glUniform1f(glGetUniformLocation(boxProgram_,"uNight"),lighting.night);
    glUniform1f(glGetUniformLocation(boxProgram_,"uLeftX"),lighting.leftX);
    glUniform1i(glGetUniformLocation(boxProgram_,"uRight"),4);
    glUniform1i(glGetUniformLocation(boxProgram_,"uPlanar"),planar);
    if(planar){
        std::array<glm::vec4,24> bases{};
        int count=0;
        for(const Box& box : scene.boxes){
            if((box.center.z > -8 || box.center.z < lab::filterEntranceZ) && box.center.y > 0 && box.center.y-box.size.y*.5f < .002f
                && std::abs(box.center.z-eye.z)<14.f && box.size.x<3.5f && box.size.z<3.5f
                && box.size.x>.39f && box.size.z>.35f && box.yaw==0
                && count < static_cast<int>(bases.size())){
                bases[count++]={box.center.x,box.center.z,box.size.x*.5f,box.size.z*.5f};
            }
        }
        glUniform1i(glGetUniformLocation(boxProgram_,"uBaseCount"),count);
        glUniform4fv(glGetUniformLocation(boxProgram_,"uBases[0]"),count,glm::value_ptr(bases[0]));
    }
    glUniform1i(glGetUniformLocation(boxProgram_,"uFloor"),2);
    glUniform1i(glGetUniformLocation(boxProgram_,"uWindow"),3);
    for(int i=0;i<lighting.planeCount;++i){
        glActiveTexture(GL_TEXTURE2+i);
        glBindTexture(GL_TEXTURE_2D,planar?reflectionTextures_[mirrorTargetCount+i]:0);
    }
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D_ARRAY, shadowMap_);
    glUniform1i(boxUniforms_.shadowMap, 0);
    glUniform1i(boxUniforms_.spotCount, lighting.spotCount);
    glUniformMatrix4fv(boxUniforms_.lightViewProjection, maxSpots, GL_FALSE, glm::value_ptr(lighting.matrices[0]));
    glUniform4fv(boxUniforms_.spotPositions, lighting.spotCount, glm::value_ptr(lighting.spotPositions[0]));
    glUniform4fv(boxUniforms_.spotDirections, lighting.spotCount, glm::value_ptr(lighting.spotDirections[0]));
    glUniform4fv(boxUniforms_.spotColors, lighting.spotCount, glm::value_ptr(lighting.spotColors[0]));
    glUniform1fv(boxUniforms_.spotRange, lighting.spotCount, lighting.spotRange.data());
    const BeamSpot spot = scene.filterSpot.value_or(BeamSpot{glm::vec3(0), glm::vec3(0), glm::vec3(0)});
    glUniform3fv(boxUniforms_.beamSpotCenter, 1, glm::value_ptr(spot.center));
    glUniform3fv(boxUniforms_.beamSpotNormal, 1, glm::value_ptr(spot.normal));
    glUniform3fv(boxUniforms_.beamSpotColor, 1, glm::value_ptr(spot.color));
    glUniform1i(boxUniforms_.lightCount, lighting.lightCount);
    glUniform4fv(boxUniforms_.lightPositions, lighting.lightCount, glm::value_ptr(lighting.lightPositions[0]));
    glUniform4fv(boxUniforms_.lightColors, lighting.lightCount, glm::value_ptr(lighting.lightColors[0]));
    auto drawMesh = [&](const Box& box, const glm::mat4& rotation, int first, int count) {
        const auto model = glm::scale(rotation, box.size);
        // The inverse transpose of R*S equals R*inverse(S) for this box transform.
        const glm::mat3 normalMatrix = glm::mat3(glm::scale(rotation, 1.0f / box.size));
        glUniformMatrix4fv(boxUniforms_.model, 1, GL_FALSE, glm::value_ptr(model));
        glUniformMatrix3fv(boxUniforms_.normalMatrix, 1, GL_FALSE, glm::value_ptr(normalMatrix));
        glUniform3fv(boxUniforms_.color, 1, glm::value_ptr(box.color));
        const float pulse=box.pulse ? 1.f+.24f*glm::sin(lighting.time*4.f) : 1.f;
        glUniform1f(boxUniforms_.emission, box.emission*pulse);
        glUniform1i(boxUniforms_.material,int(box.material));
        glUniform1f(boxUniforms_.opacity, box.opacity);
        glUniform1f(boxUniforms_.roughness, box.roughness);
        glUniform1f(boxUniforms_.metalness, box.metalness);
        glm::vec3 mirrorFacing(0.0f);
        if (box.surface == Surface::Mirror) {
            const auto found = std::find(mirrorFaces.begin(), mirrorFaces.end(), &box);
            if (found != mirrorFaces.end()) {
                mirrorFacing = mirrorNormal(box.yaw);
                glActiveTexture(GL_TEXTURE1);
                glBindTexture(GL_TEXTURE_2D, reflectionTextures_[found - mirrorFaces.begin()]);
                glActiveTexture(GL_TEXTURE0);
            }
        }
        glUniform3fv(boxUniforms_.mirrorNormal, 1, glm::value_ptr(mirrorFacing));
        glDrawArrays(GL_TRIANGLES, first, count);
    };
    auto drawBox = [&](const Box& box) {
        const auto range=meshRange(box);
        drawMesh(box,boxPose(box),range.first,range.count);
    };
    std::vector<const Box*> glass;
    const Frustum bounds(viewProjection);
    for (auto list : {&scene.boxes,&scene.details}) for (const Box& box : *list) {
        if(box.mesh==Mesh::Hidden || !bounds.visible(box)) continue;
        if (box.opacity < 1.0f) {
            glass.push_back(&box);
        } else {
            drawBox(box);
        }
    }
    const bool firstPerson = !clipPlane && scene.player && glm::distance(scene.player->eye, eye) < 0.30f;
    drawPlayerParts(scene, [&](const glm::mat4& pose, const PlayerPart& part) {
        if (!firstPerson || part.lowerBody) {
            Box suit{{}, part.size, part.color};
            suit.roughness = part.roughness;
            suit.emission = part.emission;
            drawMesh(suit, pose, cubeVertexCount + bevelVertexCount_, sphereVertexCount_);
        }
    });

    glUniform1f(boxUniforms_.opacity,1.f);
    glUniform3f(boxUniforms_.mirrorNormal,0,0,0);
    drawStructure(scene,viewProjection,boxProgram_);
    // Draw the sky only where opaque geometry left the far depth untouched.
    glDisable(GL_CLIP_DISTANCE0);
    glDisable(GL_CULL_FACE);
    glDepthFunc(GL_LEQUAL);
    glUseProgram(sky_);
    glUniform1f(glGetUniformLocation(sky_,"night"),lighting.night);
    glUniform3fv(glGetUniformLocation(sky_,"eye"),1,glm::value_ptr(eye));
    glUniform3fv(glGetUniformLocation(sky_,"sun"),1,glm::value_ptr(lighting.sun));
    glUniform1f(glGetUniformLocation(sky_,"grid"),grid);
    glUniform1f(glGetUniformLocation(sky_,"time"),lighting.time);
    glUniformMatrix4fv(glGetUniformLocation(sky_,"inverseVP"),1,GL_FALSE,glm::value_ptr(glm::inverse(viewProjection)));
    glDrawArrays(GL_TRIANGLES,0,3);
    glDepthFunc(GL_LESS);

    // Sample the finished opaque depth without simultaneously attaching it
    // for writing. Reflection views have their own full-resolution depth.
    const GLuint viewDepth=planar?depth_:reflectionDepth_;
    glDisable(GL_CLIP_DISTANCE0);
    glDisable(GL_DEPTH_TEST);
    glDepthMask(GL_FALSE);
    glFramebufferTexture2D(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,GL_TEXTURE_2D,0,0);
    glActiveTexture(GL_TEXTURE10);
    glBindTexture(GL_TEXTURE_2D,viewDepth);
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE,GL_ONE);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_FRONT);
    glUseProgram(beamProgram_);
    const auto& u=beamUniforms_;
    glUniform1i(u.depth,10);
    glUniform1f(u.time,lighting.time);
    glUniformMatrix4fv(u.vp,1,GL_FALSE,glm::value_ptr(viewProjection));
    glUniformMatrix4fv(u.inverseVP,1,GL_FALSE,glm::value_ptr(glm::inverse(viewProjection)));
    glUniform3fv(u.eye,1,glm::value_ptr(eye));
    glUniform4fv(u.plane,1,glm::value_ptr(clip));
    glBindVertexArray(beamVao_);
    glDrawArraysInstanced(GL_TRIANGLES,0,cubeVertexCount,lighting.beamCount);
    glBindVertexArray(vertexArray_);
    glCullFace(GL_BACK);
    glDisable(GL_CULL_FACE);
    glBindTexture(GL_TEXTURE_2D,0);
    glActiveTexture(GL_TEXTURE0);
    glFramebufferTexture2D(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,GL_TEXTURE_2D,viewDepth,0);
    glEnable(GL_DEPTH_TEST);
    if(clipPlane) glEnable(GL_CLIP_DISTANCE0);
    glBlendFunc(GL_SRC_ALPHA,GL_ONE);
    // Include motes in instrument mirrors; skip distant reflected views.
    if(planar || (clipPlane && glm::abs(clip.y)<.1f && glm::abs(clip.z)>.01f)){
        bindPath(dust_);
        glUniform4fv(glGetUniformLocation(dust_,"clipPlane"),1,glm::value_ptr(clip));
        glUniform1f(glGetUniformLocation(dust_,"night"),lighting.night);
        glUniform1f(glGetUniformLocation(dust_,"pulse"),scene.powerTime);
        glUniformMatrix4fv(glGetUniformLocation(dust_,"vp"),1,GL_FALSE,glm::value_ptr(viewProjection));
        glUniformMatrix4fv(glGetUniformLocation(dust_,"lightVP"),1,GL_FALSE,glm::value_ptr(lighting.matrices[3]));
        glUniform1f(glGetUniformLocation(dust_,"time"),lighting.time);
        glUniform1f(glGetUniformLocation(dust_,"height"),float(height));
        glEnable(GL_PROGRAM_POINT_SIZE);
        glDrawArrays(GL_POINTS,0,scene.powerTime>0 && scene.powerTime<1 ? 4130 : 3950);
        glDrawArrays(GL_POINTS,4130,scene.coreStart<scene.beams.size()?72000:scene.prismStart<scene.beams.size()?54000:36000);
        glDisable(GL_PROGRAM_POINT_SIZE);
    }
    // Blend the panes with the scene and beams already behind them.
    std::stable_sort(glass.begin(), glass.end(), [eye](const Box* lhs, const Box* rhs) {
        const glm::vec3 a = lhs->center - eye;
        const glm::vec3 b = rhs->center - eye;
        return glm::dot(a, a) > glm::dot(b, b);
    });
    glEnable(GL_CULL_FACE);
    glUseProgram(boxProgram_);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    const auto prism=[](const Box* b){return b->mesh==Mesh::Prism || b->mesh==Mesh::Guide;};
    if(planar && std::any_of(glass.begin(),glass.end(),prism)){
        glActiveTexture(GL_TEXTURE11);
        glBindTexture(GL_TEXTURE_2D,refraction_);
        glCopyTexSubImage2D(GL_TEXTURE_2D,0,0,0,0,0,width,height);
        glActiveTexture(GL_TEXTURE0);
    }
    const GLint glassFlag=glGetUniformLocation(boxProgram_,"opticalGlass");
    for(const Box* pane:glass){
        glUniform1i(glassFlag,prism(pane));
        drawBox(*pane);
    }
    glUniform1i(glassFlag,0);
    glBindTexture(GL_TEXTURE_2D_ARRAY, 0);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, 0);
    glActiveTexture(GL_TEXTURE0);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    glDisable(GL_CLIP_DISTANCE0);
    glFrontFace(GL_CCW);
    glBindVertexArray(0);
}
