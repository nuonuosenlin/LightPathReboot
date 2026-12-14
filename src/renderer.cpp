#include "renderer.hpp"
#include <fstream>
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_JPEG
#define STBI_NO_STDIO
#include <stb_image.h>
#include "dusk.hpp"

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

void main()
{
    gl_Position = uLightViewProjection * uModel * vec4(aPosition, 1.0);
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
void main()
{
    vec4 world = uModel * vec4(aPosition, 1.0);
    vPosition = world.xyz;
    vNormal = uNormalMatrix * aNormal;
    objectSize=vec3(length(uModel[0].xyz),length(uModel[1].xyz),length(uModel[2].xyz));
    objectX=normalize(uModel[0].xyz);
    objectOffset=uModel[3].xyz;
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
out vec4 fragColor;
uniform vec3 uEye;
uniform vec3 uColor;
uniform float uEmission;
uniform bool uTiled;
uniform float uOpacity;
uniform float uRoughness;
uniform float uMetalness;
uniform sampler2DArray baseMap, normalMap, armMap, rawShadow;
uniform sampler2D environment;
uniform bool texturesOn, softShadows, probeOn;
float metal;
vec3 skyLight(vec3 dir,float lod){
    vec2 st=vec2(atan(dir.z,dir.x)/6.2831853,asin(clamp(dir.y,-1.,1.))/3.1415926)+.5;
    return textureLod(environment,st,lod).rgb;
}
uniform int uLightCount;
uniform vec4 uLightPositions[12];
uniform vec4 uLightColors[12];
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
uniform sampler2D uFloor, uWindow, uRight;
uniform float uNight, uLeftX;
uniform bool uPlanar;
uniform vec3 uSun;
uniform int pathCount;
uniform vec3 pathA[16], pathB[16], flux[16];
uniform vec4 uBases[12];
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
    vec3 color = uColor;
    float roughness = uRoughness;
    bool lab=vPosition.z > -20.65;
    bool spectrum=!lab;
    bool slab=uTiled && normal.y>.8;
    bool facade=uOpacity<1. && abs(normal.x)>.99 && abs(vPosition.x-uLeftX)<.08;
    bool rightPane=uOpacity<1. && abs(vPosition.x-5.17)<.05 && uLeftX>1. && vPosition.z > -20.6;
    metal=uMetalness;
    float cavity=1.;
    if(texturesOn && uEmission==0. && uOpacity==1. && roughness>.11){
        // Keep moving equipment in its own basis; floor panels share world UVs.
        vec3 t=abs(dot(normal,objectX))>.8?normalize(cross(objectX,vec3(0,1,0))):objectX;
        t=normalize(t-normal*dot(t,normal));
        vec3 b=cross(normal,t);
        vec3 local=slab?vPosition:vPosition-objectOffset;
        vec2 st=vec2(dot(t,local),dot(b,local));
        bool housing=all(lessThan(objectSize,vec3(2.))) && objectSize.x>.59 &&
                     objectSize.z>.59 && objectSize.y>.2 && objectOffset.y<1.;
        bool hardware=housing && !slab;
        bool trim=!slab && !hardware && (metal>.1 || min(objectSize.x,objectSize.z)<.19);
        if(trim) metal=max(metal,.38);
        float layer=slab?0.:(hardware?2.:1.);
        vec3 coord=vec3(st/(slab?2.72:hardware?.94:2.8),layer);
        vec3 albedo=texture(baseMap,coord).rgb;
        vec3 arm=texture(armMap,coord).rgb;
        vec3 map=texture(normalMap,coord).rgb*2.-1.;
        float base=slab?.056:hardware?.035:.236;
        float value=dot(albedo,vec3(.25,.6,.15))/base;
        color*=mix(1.,clamp(value,.35,2.15),slab?.45:hardware?.21:trim?.11:.29);
        color*=mix(vec3(1.),albedo/max(.015,dot(albedo,vec3(.25,.6,.15))),.08);
        cavity=mix(1.,arm.r,.68);
        metal=max(metal,arm.b*(hardware?.72:.12));
        roughness=clamp((slab?.385:roughness)+(arm.g-(slab?.68:hardware?.59:.77))*.48,.19,.89);
        normal=normalize(normal+(t*map.x+b*map.y)*(slab?.21:hardware?.23:trim?.13:.31));
        if(slab){
            vec2 uv=st/1.36;
            vec2 edge=abs(fract(uv+.5)-.5);
            vec2 aa=fwidth(uv);
            vec2 seam=1.-smoothstep(vec2(.006)-aa,vec2(.006)+aa,edge);
            float grout=max(seam.x,seam.y);
            color*=mix(1.,.34,grout);
            roughness=mix(roughness,.91,grout);
        }
    }
    // Mip-filtered sky probe, modulated by window exposure and room bounce.
    float exposure=clamp(.56-.052*vPosition.x,.14,.94);
    if(vPosition.z < -8.14 && lab) exposure=.85;
    vec3 diffuseSky=skyLight(normalize(normal+vec3(-.68,.38,.06)),6.7);
    vec3 reflection=reflect(-viewDir,normal);
    vec3 env=skyLight(reflection,1.5+roughness*5.8);
    float grazing=pow(1.-clamp(dot(normal,viewDir),0.,1.),5.);
    vec3 F0=mix(vec3(.04),color,metal);
    vec3 F=F0+(max(vec3(1.-roughness),F0)-F0)*grazing;
    vec3 lighting=color*mix(vec3(.046,.052,.075),vec3(.088,.097,.135),
                             normal.y*.5+.5)*(1.-.55*metal);
    if(probeOn) lighting+=color*(1.-metal)*diffuseSky*exposure*.32;
    if(probeOn) lighting+=env*F*exposure*(slab?.13:.58)*(.5+.45*max(0.,-reflection.x));
    lighting*=cavity;
    for (int i = 0; i < uLightCount; ++i) {
        vec3 delta = uLightPositions[i].xyz - vPosition;
        float distanceSquared = max(dot(delta, delta), 0.01);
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
    if(spectrum){
        lighting+=color*vec3(.028,.056,.18)*clamp(.72-.06*vPosition.x,.1,1.);
        // A finite line emitter approximation. Use the traced ends so shadows cut
        // both the visible ray and the light it casts on nearby surfaces.
        for(int i=0;i<pathCount;++i){
            vec3 axis=pathB[i]-pathA[i];
            float t=clamp(dot(vPosition-pathA[i],axis)/max(dot(axis,axis),1e-6),0.,1.);
            vec3 delta=pathA[i]+t*axis-vPosition;
            float d2=dot(delta,delta);
            float wrap=max(.0,dot(normal,delta)*inversesqrt(d2+.0001));
            float weight=(.06+.94*wrap)*max(0.,1.-d2*.29)/(.14+d2);
            lighting+=flux[i]*color*weight*.65;
            float r=distance(vPosition,pathB[i]);
            lighting+=flux[i]*exp(-r*r*76.)*1.35*step(.001,-dot(axis,normal));
        }
    }
    if(lab){
        float openSky=clamp(.55-.052*vPosition.x,0.,1.);
        lighting+=color*(vec3(.085,.13,.36)*openSky*(.7-.3*normal.x)
                       +vec3(.12,.045,.022)*max(-normal.y,0.));
        if(dot(normal,uSun)>0. && uSun.y>0.)
            lighting+=smoothstep(0.,.09,uSun.y)*vec3(6.4,2.32,.98)*shadowVisibility(3,normalize(vNormal))
                    *evaluateLight(normal,viewDir,uSun,color,roughness);
        vec3 reflected=reflect(-viewDir,normal);
        if(reflected.x<-.01 && !slab && vPosition.z > -8.14){
            vec3 hit=vPosition+reflected*((-7.91-vPosition.x)/reflected.x);
            float edge=min(2.1-abs(hit.y-2.36),8.-abs(hit.z));
            lighting+=mix(vec3(.67,.32,.29),vec3(.14,.19,.48),uNight)*smoothstep(-.5,.55,edge)
                     *(.055+uMetalness*.38)*(1.-roughness);
        }
    }
    {
        if(slab && uPlanar){
            vec2 uv=gl_FragCoord.xy/uViewportSize+normal.xz*.021;
            float fresnel=pow(1.-clamp(dot(viewDir,normal),0.,1.),4.);
            lighting+=textureLod(uFloor,uv,roughness*5.).rgb
                     *(.082+.34*fresnel)*(1.-smoothstep(.56,.9,roughness));
            // Approximate near-field occlusion from the actual pedestal footprints.
            float gap=vPosition.z < -8.14 ? 2.-abs(vPosition.x-3.2) : 8.-max(abs(vPosition.x),abs(vPosition.z));
            if(spectrum) gap=min(7.9-abs(vPosition.x-3.2),6.5-abs(vPosition.z+27.2));
            for(int i=0;i<uBaseCount;i++){
                vec4 base=uBases[i];
                gap=min(gap,length(max(abs(vPosition.xz-base.xy)-base.zw,vec2(0))));
            }
            lighting*=1.-.65*exp(-max(gap,0.)*9.);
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
    lighting += uEmission * uColor;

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
    if((facade || rightPane) && uPlanar){
        displayColor=rightPane ? texture(uRight,gl_FragCoord.xy/uViewportSize).rgb : texture(uWindow,gl_FragCoord.xy/uViewportSize).rgb;
        opacity=.072+.54*pow(1.-min(1.,abs(dot(normal,viewDir))),4.);
    }
    if(spectrum && uOpacity>.2 && uOpacity<.9 && uPlanar && uLeftX < -4. && uLeftX > -6.){
        float grazing=pow(1.-clamp(abs(dot(normal,viewDir)),0.,1.),5.);
        float fresnel=.045+.955*grazing;
        vec3 reflected=texture(uRight,gl_FragCoord.xy/uViewportSize).rgb;
        opacity=mix(.43,.95,fresnel);
        displayColor=mix(.76*uColor+lighting*.25,reflected,fresnel/opacity);
    }
    if (dot(normal, uMirrorNormal) > 0.999) {
        vec3 reflected = texture(uMirrorTexture, gl_FragCoord.xy / uViewportSize).rgb;
        displayColor = mix(displayColor, reflected, 0.94) * vec3(0.975, 0.991, 1.0);
    }
    // Do not propagate an invalid sample through mirrors and downsampled bloom.
    if(any(isnan(displayColor)) || any(isinf(displayColor))) displayColor=uColor*.12;
    fragColor = vec4(clamp(displayColor,0.,128.), opacity);
}
)";

const char* beamVertex = R"(#version 330 core
uniform mat4 uViewProjection;
uniform vec3 uStart;
uniform vec3 uEnd;
uniform vec3 uSide;
uniform vec4 uClipPlane;
out float vAcross;

void main()
{
    const vec2 corners[4] = vec2[4](vec2(0.0, -1.0), vec2(0.0, 1.0),
                                   vec2(1.0, -1.0), vec2(1.0, 1.0));
    vec2 corner = corners[gl_VertexID];
    vec3 world = mix(uStart, uEnd, corner.x) + uSide * corner.y;
    vAcross = corner.y;
    gl_ClipDistance[0] = dot(vec4(world, 1.0), uClipPlane);
    gl_Position = uViewProjection * vec4(world, 1.0);
}
)";

const char* beamFragment = R"(#version 330 core
in float vAcross;
out vec4 fragColor;
uniform vec3 uColor;

void main()
{
    float x = abs(vAcross);
    float antialias = max(fwidth(vAcross), 0.015);
    float core = 1.0 - smoothstep(0.085 - antialias, 0.15 + antialias, x);
    float halo = exp(-5.0 * x * x) * (1.0 - smoothstep(0.58, 1.0, x));
    float peak = max(uColor.r, max(uColor.g, uColor.b));
    fragColor = vec4(2.25*mix(uColor, vec3(peak), 0.27 * core),
                     0.71 * core + 0.12 * halo);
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

template <typename Draw>
void drawPlayerParts(const Scene& scene, const Draw& draw)
{
    if (!scene.player) {
        return;
    }
    const auto pose = glm::rotate(glm::translate(glm::mat4(1.0f), scene.player->feet()),
                                  scene.player->yaw, glm::vec3(0, 1, 0));
    for (const auto& part : playerParts) {
        draw(glm::translate(pose, part.center), part);
    }
}

glm::mat4 boxPose(const Box& box)
{
    const auto translation = glm::translate(glm::mat4(1.0f), box.center);
    return glm::rotate(translation, box.yaw, glm::vec3(0, 1, 0));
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

struct Renderer::Lighting {
    float time = 0;
    float night = 0;
    float leftX = 0;
    glm::vec3 sun{};
    int spotCount = 0;
    int lightCount = 0;
    std::array<glm::mat4, maxSpots> matrices{};
    std::array<glm::vec4, maxSpots> spotPositions{}, spotDirections{}, spotColors{};
    std::array<float, maxSpots> spotRange{};
    std::array<glm::vec4, 12> lightPositions{}, lightColors{};
};

Renderer::~Renderer()
{
    glDeleteProgram(sky_);
    glDeleteProgram(dust_);
    glDeleteProgram(finish_);
    glDeleteTextures(1,&hdr_);
    glDeleteTextures(1,&depth_);
    glDeleteTextures(3,maps_.data());
    glDeleteSamplers(1,&rawDepthSampler_);
    glDeleteTextures(1,&environment_);
    glDeleteTextures(1,&display_);
    glDeleteFramebuffers(1,&postFbo_);
    glDeleteProgram(aa_);
    glDeleteFramebuffers(1,&hdrFbo_);
    glDeleteTextures(static_cast<GLsizei>(reflectionTextures_.size()), reflectionTextures_.data());
    glDeleteRenderbuffers(1, &reflectionDepth_);
    glDeleteFramebuffers(1, &reflectionFramebuffer_);
    glDeleteTextures(1, &shadowMap_);
    glDeleteFramebuffers(1, &shadowFramebuffer_);
    glDeleteBuffers(1, &vertexBuffer_);
    glDeleteVertexArrays(1, &vertexArray_);
    glDeleteProgram(shadowProgram_);
    glDeleteProgram(beamProgram_);
    glDeleteProgram(boxProgram_);
}

void Renderer::loadMaterials(const std::filesystem::path& folder)
{
    const char* names[]={"smooth_concrete_floor","grey_plaster","metal_plate"};
    const char* kinds[]={"diff","nor_gl","arm"};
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
    glGenSamplers(1,&rawDepthSampler_);
    glSamplerParameteri(rawDepthSampler_,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
    glSamplerParameteri(rawDepthSampler_,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
    glSamplerParameteri(rawDepthSampler_,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
    glSamplerParameteri(rawDepthSampler_,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    glGenFramebuffers(1,&postFbo_);
    glGenTextures(1,&display_);
    glGenTextures(1,&environment_);
    glBindTexture(GL_TEXTURE_2D,environment_);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA16F,512,256,0,GL_RGBA,GL_FLOAT,nullptr);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
    glBindTexture(GL_TEXTURE_2D,0);
    aa_=makeProgram(dusk::fullscreen,dusk::fxaa);
    sky_ = makeProgram(dusk::fullscreen,dusk::sky);
    dust_ = makeProgram(dusk::motes,dusk::dust);
    finish_ = makeProgram(dusk::fullscreen,dusk::finalPass);
    glGenFramebuffers(1,&hdrFbo_);
    glGenTextures(1,&hdr_);
    glGenTextures(1,&depth_);
    boxProgram_ = makeProgram(boxVertex, boxFragment);
    beamProgram_ = makeProgram(beamVertex, beamFragment);
    shadowProgram_ = makeProgram(shadowVertex, shadowFragment);
    auto boxUniform = [&](const char* name) { return glGetUniformLocation(boxProgram_, name); };
    auto beamUniform = [&](const char* name) { return glGetUniformLocation(beamProgram_, name); };
    boxUniforms_ = {boxUniform("uModel"), boxUniform("uNormalMatrix"), boxUniform("uViewProjection"),
                    boxUniform("uEye"), boxUniform("uColor"), boxUniform("uEmission"), boxUniform("uTiled"),
                    boxUniform("uOpacity"), boxUniform("uRoughness"), boxUniform("uMetalness"),
                    boxUniform("uLightCount"), boxUniform("uLightPositions[0]"), boxUniform("uLightColors[0]"),
                    boxUniform("uShadowMap"), boxUniform("uSpotCount"), boxUniform("uLightViewProjection[0]"),
                    boxUniform("uSpotPositions[0]"), boxUniform("uSpotDirections[0]"), boxUniform("uSpotColors[0]"),
                    boxUniform("uSpotRange[0]"),
                    boxUniform("uBeamSpotCenter"), boxUniform("uBeamSpotNormal"), boxUniform("uBeamSpotColor"),
                    boxUniform("uClipPlane"), boxUniform("uMirrorTexture"), boxUniform("uMirrorNormal"),
                    boxUniform("uViewportSize")};
    beamUniforms_ = {beamUniform("uViewProjection"), beamUniform("uStart"), beamUniform("uEnd"),
                     beamUniform("uSide"), beamUniform("uColor"), beamUniform("uClipPlane")};
    shadowUniforms_ = {glGetUniformLocation(shadowProgram_, "uModel"),
                       glGetUniformLocation(shadowProgram_, "uLightViewProjection")};

    const auto cube = makeCube();
    std::vector<Vertex> vertices(cube.begin(), cube.end());
    appendBeveledCube(vertices);
    bevelVertexCount_ = static_cast<int>(vertices.size()) - cubeVertexCount;
    appendSphere(vertices);
    sphereVertexCount_ = static_cast<int>(vertices.size()) - cubeVertexCount - bevelVertexCount_;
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
    glGenRenderbuffers(1, &reflectionDepth_);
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
    glBindRenderbuffer(GL_RENDERBUFFER, reflectionDepth_);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, width, height);
    glBindRenderbuffer(GL_RENDERBUFFER, 0);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, reflectionDepth_);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, reflectionTextures_[0], 0);
    const GLenum status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    if (status != GL_FRAMEBUFFER_COMPLETE) {
        throw std::runtime_error("Could not create the mirror framebuffer: " + std::to_string(status));
    }
    reflectionWidth_ = width;
    reflectionHeight_ = height;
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
    for (const Box& box : scene.boxes) {
        if (box.opacity < 1.0f) {
            continue;
        }
        const auto model = glm::scale(boxPose(box), box.size);
        glUniformMatrix4fv(shadowUniforms_.model, 1, GL_FALSE, glm::value_ptr(model));
        glDrawArrays(GL_TRIANGLES, box.bevel ? cubeVertexCount : 0,
                     box.bevel ? bevelVertexCount_ : cubeVertexCount);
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
    lighting.time=time;
    const float progress=scene.powerTime/lab::sunsetDuration;
    lighting.night=glm::smoothstep(0.f,1.f,progress);
    lighting.sun=glm::normalize(glm::vec3(-1,.172f-.33f*progress,-.47f));
    lighting.leftX=eye.z > -8.4f ? -7.91f : (eye.z > lab::filterEntranceZ ? 1.23f : -4.73f);
    const glm::vec3 center(0,1,-6);
    lighting.matrices[3]=glm::ortho(-17.f,17.f,-8.f,8.f,1.f,60.f)
        *glm::lookAt(center+lighting.sun*30.f,center,glm::vec3(0,1,0));
    drawShadowMap(scene,lighting.matrices[3],3);
    lighting.spotCount = std::min(static_cast<int>(scene.spotLights.size()), maxSpots-1);
    for (int i = 0; i < lighting.spotCount; ++i) {
        const SpotLight& spot = scene.spotLights[i];
        const auto projection = glm::perspective(spot.outerAngle * 2.0f, 1.0f, 0.16f, spot.source.range);
        const auto view = glm::lookAt(spot.source.position, spot.target, glm::vec3(0, 1, 0));
        lighting.matrices[i] = projection * view;
        lighting.spotPositions[i] = {spot.source.position, spot.source.strength};
        lighting.spotDirections[i] = {glm::normalize(spot.target - spot.source.position), glm::cos(spot.outerAngle)};
        lighting.spotColors[i] = {spot.source.color, glm::cos(spot.innerAngle)};
        lighting.spotRange[i] = spot.source.range;
        drawShadowMap(scene, lighting.matrices[i], i);
    }
    lighting.lightCount = static_cast<int>(std::min(scene.lights.size(), lighting.lightPositions.size()));
    for (int i = 0; i < lighting.lightCount; ++i) {
        lighting.lightPositions[i] = {scene.lights[i].position, scene.lights[i].strength};
        lighting.lightColors[i] = {scene.lights[i].color, scene.lights[i].range};
    }

    // Reuse the sky shader as a dynamic latitude-longitude lighting probe.
    glBindFramebuffer(GL_FRAMEBUFFER,postFbo_);
    glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,environment_,0);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glViewport(0,0,512,256);
    glBindVertexArray(vertexArray_);
    glUseProgram(sky_);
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

    MirrorFaces faces{};
    std::size_t mirrorCount = 0;
    for (const Box& box : scene.boxes) {
        if (box.surface != Surface::Mirror || mirrorCount == faces.size()) {
            continue;
        }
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
        for(int i=0;i<(lighting.leftX>-6.f ? 3 : 2);++i){
            const GLuint target=reflectionTextures_[mirrorTargetCount+i];
            glBindFramebuffer(GL_FRAMEBUFFER,reflectionFramebuffer_);
            glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,target,0);
            auto transform=reflectionTransform(planes[i]);
            drawView(scene,lighting,viewProjection*transform,glm::vec3(transform*glm::vec4(eye,1)),
                     reflectionWidth_,reflectionHeight_,{},planes[i]-glm::vec4(0,0,0,.003f));
            if(i==0){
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
    glUseProgram(finish_);
    glUniform1i(glGetUniformLocation(finish_,"aoOn"),effects[1]);
    glUniform1i(glGetUniformLocation(finish_,"depthTex"),1);
    glUniformMatrix4fv(glGetUniformLocation(finish_,"inverseVP"),1,GL_FALSE,glm::value_ptr(glm::inverse(viewProjection)));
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
        std::array<glm::vec3,16> start{}, end{}, flux{};
        int count=0;
        for(std::size_t i=scene.spectrumStart;i<scene.beams.size() && count<16;++i){
            start[count]=scene.beams[i].start;
            end[count]=scene.beams[i].end;
            flux[count++]=scene.beams[i].color;
        }
        glUniform1i(glGetUniformLocation(program,"pathCount"),count);
        glUniform3fv(glGetUniformLocation(program,"pathA[0]"),count,glm::value_ptr(start[0]));
        glUniform3fv(glGetUniformLocation(program,"pathB[0]"),count,glm::value_ptr(end[0]));
        glUniform3fv(glGetUniformLocation(program,"flux[0]"),count,glm::value_ptr(flux[0]));
    };
    bindPath(boxProgram_);
    glUniform1i(glGetUniformLocation(boxProgram_,"texturesOn"),effects[0]);
    glUniform1i(glGetUniformLocation(boxProgram_,"softShadows"),effects[2]);
    glUniform1i(glGetUniformLocation(boxProgram_,"probeOn"),effects[3]);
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
    const bool planar=!clipPlane;
    glUniform3fv(glGetUniformLocation(boxProgram_,"uSun"),1,glm::value_ptr(lighting.sun));
    glUniform1f(glGetUniformLocation(boxProgram_,"uNight"),lighting.night);
    glUniform1f(glGetUniformLocation(boxProgram_,"uLeftX"),lighting.leftX);
    glUniform1i(glGetUniformLocation(boxProgram_,"uRight"),4);
    glUniform1i(glGetUniformLocation(boxProgram_,"uPlanar"),planar);
    if(planar){
        std::array<glm::vec4,12> bases{};
        int count=0;
        for(const Box& box : scene.boxes){
            if((box.center.z > -8 || box.center.z < lab::filterEntranceZ) && box.center.y > 0 && box.center.y-box.size.y*.5f < .002f
                && box.size.x < 2 && box.size.z < 2 && box.size.x > .5f && box.yaw == 0
                && count < static_cast<int>(bases.size())){
                bases[count++]={box.center.x,box.center.z,box.size.x*.5f,box.size.z*.5f};
            }
        }
        glUniform1i(glGetUniformLocation(boxProgram_,"uBaseCount"),count);
        glUniform4fv(glGetUniformLocation(boxProgram_,"uBases[0]"),count,glm::value_ptr(bases[0]));
    }
    glUniform1i(glGetUniformLocation(boxProgram_,"uFloor"),2);
    glUniform1i(glGetUniformLocation(boxProgram_,"uWindow"),3);
    for(int i=0;i<(lighting.leftX>-6.f ? 3 : 2);++i){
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
        glUniform1f(boxUniforms_.emission, box.emission);
        glUniform1i(boxUniforms_.tiled, box.tiled);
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
        drawMesh(box, boxPose(box), box.bevel ? cubeVertexCount : 0,
                 box.bevel ? bevelVertexCount_ : cubeVertexCount);
    };
    std::vector<const Box*> glass;
    for (const Box& box : scene.boxes) {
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
            suit.roughness = 0.74f;
            drawMesh(suit, pose, cubeVertexCount + bevelVertexCount_, sphereVertexCount_);
        }
    });

    // Draw the sky only where opaque geometry left the far depth untouched.
    glDisable(GL_CLIP_DISTANCE0);
    glDisable(GL_CULL_FACE);
    glDepthFunc(GL_LEQUAL);
    glUseProgram(sky_);
    glUniform1f(glGetUniformLocation(sky_,"night"),lighting.night);
    glUniform3fv(glGetUniformLocation(sky_,"eye"),1,glm::value_ptr(eye));
    glUniform3fv(glGetUniformLocation(sky_,"sun"),1,glm::value_ptr(lighting.sun));
    glUniform1f(glGetUniformLocation(sky_,"time"),lighting.time);
    glUniformMatrix4fv(glGetUniformLocation(sky_,"inverseVP"),1,GL_FALSE,glm::value_ptr(glm::inverse(viewProjection)));
    glDrawArrays(GL_TRIANGLES,0,3);
    glDepthFunc(GL_LESS);
    if(clipPlane) glEnable(GL_CLIP_DISTANCE0);

    // Test against the opaque geometry, but preserve its depth for subsequent beams.
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    glDepthMask(GL_FALSE);
    glUseProgram(beamProgram_);
    glUniformMatrix4fv(beamUniforms_.viewProjection, 1, GL_FALSE, glm::value_ptr(viewProjection));
    glUniform4fv(beamUniforms_.clipPlane, 1, glm::value_ptr(clip));
    for (const BeamSegment& beam : scene.beams) {
        const glm::vec3 direction = beam.end - beam.start;
        if (glm::dot(direction, direction) < 0.000001f) {
            continue;
        }
        glm::vec3 side = glm::cross(direction, eye - beam.start);
        if (glm::dot(side, side) < 0.000001f) {
            side = glm::cross(direction, glm::vec3(0, 1, 0));
            if (glm::dot(side, side) < 0.000001f) {
                side = glm::cross(direction, glm::vec3(1, 0, 0));
            }
        }
        side = glm::normalize(side) * 0.105f;
        glUniform3fv(beamUniforms_.start, 1, glm::value_ptr(beam.start));
        glUniform3fv(beamUniforms_.end, 1, glm::value_ptr(beam.end));
        glUniform3fv(beamUniforms_.side, 1, glm::value_ptr(side));
        glUniform3fv(beamUniforms_.color, 1, glm::value_ptr(beam.color));
        glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    }

    if(planar){
        bindPath(dust_);
        glUniform1f(glGetUniformLocation(dust_,"night"),lighting.night);
        glUniform1f(glGetUniformLocation(dust_,"pulse"),scene.powerTime);
        glUniformMatrix4fv(glGetUniformLocation(dust_,"vp"),1,GL_FALSE,glm::value_ptr(viewProjection));
        glUniformMatrix4fv(glGetUniformLocation(dust_,"lightVP"),1,GL_FALSE,glm::value_ptr(lighting.matrices[3]));
        glUniform1f(glGetUniformLocation(dust_,"time"),lighting.time);
        glUniform1f(glGetUniformLocation(dust_,"height"),float(height));
        glEnable(GL_PROGRAM_POINT_SIZE);
        glDrawArrays(GL_POINTS,0,scene.powerTime>0 && scene.powerTime<1 ? 4130 : 3950);
        glDisable(GL_PROGRAM_POINT_SIZE);
    }
    // Blend the panes with the scene and beams already behind them.
    std::sort(glass.begin(), glass.end(), [eye](const Box* lhs, const Box* rhs) {
        const glm::vec3 a = lhs->center - eye;
        const glm::vec3 b = rhs->center - eye;
        return glm::dot(a, a) > glm::dot(b, b);
    });
    glEnable(GL_CULL_FACE);
    glUseProgram(boxProgram_);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    for (const Box* pane : glass) {
        drawBox(*pane);
    }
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
