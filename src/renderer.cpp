#include "renderer.hpp"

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
constexpr int maxSpots = 3;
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
out vec3 vPosition;
out vec3 vNormal;
void main()
{
    vec4 world = uModel * vec4(aPosition, 1.0);
    vPosition = world.xyz;
    vNormal = uNormalMatrix * aNormal;
    gl_Position = uViewProjection * world;
}
)";

const char* boxFragment = R"(#version 330 core
in vec3 vPosition;
in vec3 vNormal;
out vec4 fragColor;
uniform vec3 uEye;
uniform vec3 uColor;
uniform float uEmission;
uniform bool uTiled;
uniform float uOpacity;
uniform float uRoughness;
uniform float uMetalness;
uniform int uLightCount;
uniform vec4 uLightPositions[12];
uniform vec4 uLightColors[12];
uniform sampler2DArrayShadow uShadowMap;
uniform int uSpotCount;
uniform mat4 uLightViewProjection[3];
uniform vec4 uSpotPositions[3];
uniform vec4 uSpotDirections[3];
uniform vec4 uSpotColors[3];
uniform float uSpotRange[3];
uniform vec3 uBeamSpotCenter;
uniform vec3 uBeamSpotNormal;
uniform vec3 uBeamSpotColor;

vec3 evaluateLight(vec3 normal, vec3 viewDir, vec3 lightDir, vec3 color, float roughness)
{
    float nDotL = max(dot(normal, lightDir), 0.0);
    float nDotV = max(dot(normal, viewDir), 0.001);
    vec3 halfway = lightDir + viewDir;
    halfway *= inversesqrt(max(dot(halfway, halfway), 0.0001));
    float nDotH = max(dot(normal, halfway), 0.0);
    float vDotH = max(dot(viewDir, halfway), 0.0);
    float alphaSquared = pow(roughness, 4.0);
    float distributionDenom = nDotH * nDotH * (alphaSquared - 1.0) + 1.0;
    float distribution = alphaSquared / (3.141593 * distributionDenom * distributionDenom);
    float k = pow(roughness + 1.0, 2.0) / 8.0;
    float geometry = nDotV / (nDotV * (1.0 - k) + k) * nDotL / (nDotL * (1.0 - k) + k);
    vec3 f0 = mix(vec3(0.04), color, uMetalness);
    vec3 fresnel = f0 + (1.0 - f0) * pow(1.0 - vDotH, 5.0);
    vec3 diffuse = (1.0 - fresnel) * (1.0 - uMetalness) * color / 3.141593;
    vec3 specular = distribution * geometry * fresnel / max(4.0 * nDotV * nDotL, 0.001);
    return (diffuse + specular) * nDotL;
}

float falloff(float distanceSquared, float radius)
{
    float ratio = distanceSquared / (radius * radius);
    float cutoff = max(1.0 - ratio * ratio, 0.0);
    return cutoff * cutoff / max(distanceSquared, 0.30);
}

float shadowVisibility(int index, vec3 normal)
{
    vec4 lightClip = uLightViewProjection[index] * vec4(vPosition + normal * 0.012, 1.0);
    vec3 projected = lightClip.xyz / lightClip.w * 0.5 + 0.5;
    if (lightClip.w <= 0.0 || projected.z > 1.0) {
        return 0.0;
    }
    vec2 texel = 1.0 / vec2(textureSize(uShadowMap, 0).xy);
    float reference = projected.z - 0.00015;
    float visibility = 0.0;
    float filterRadius = 1.65 + 0.12 * min(lightClip.w, 9.0);
    for (int y = -1; y <= 1; ++y) {
        for (int x = -1; x <= 1; ++x) {
            visibility += texture(uShadowMap,
                vec4(projected.xy + vec2(x, y) * texel * filterRadius, float(index), reference));
        }
    }
    return visibility / 9.0;
}

void main()
{
    vec3 normal = normalize(vNormal);
    vec3 viewDir = normalize(uEye - vPosition);
    vec3 color = uColor;
    float roughness = uRoughness;
    if (uTiled && normal.y > 0.5) {
        vec2 uv = vPosition.xz / 1.36;
        vec2 edge = abs(fract(uv - 0.5) - 0.5);
        vec2 aa = fwidth(uv);
        vec2 seam = 1.0 - smoothstep(vec2(0.014) - aa, vec2(0.014) + aa, edge);
        float variation = fract(sin(dot(floor(uv), vec2(127.1, 311.7))) * 43758.5453);
        float grout = max(seam.x, seam.y);
        float grainA = sin(vPosition.x * 77.0 + sin(vPosition.z * 36.0));
        float grainB = sin(vPosition.z * 91.0 + sin(vPosition.x * 43.0));
        float fineDetail = 1.0 - smoothstep(0.012, 0.038, length(fwidth(vPosition.xz)));
        color *= (0.89 + variation * 0.16 + 0.035 * grainA * grainB * fineDetail)
               * mix(1.0, 0.52, grout);
        normal = normalize(normal + 0.048 * fineDetail * vec3(grainA, 0.0, grainB));
        roughness = mix(0.41 + variation * 0.19, 0.90, grout);
    }

    vec3 lighting = color * mix(vec3(0.052, 0.058, 0.065), vec3(0.108, 0.12, 0.132),
                                normal.y * 0.5 + 0.5) * (1.0 - 0.55 * uMetalness);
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
    // ACES tone-curve approximation by Krzysztof Narkowicz (CC0).
    vec3 mapped = clamp((lighting * (2.51 * lighting + 0.03))
                       / (lighting * (2.43 * lighting + 0.59) + 0.14), 0.0, 1.0);
    float opacity = uOpacity;
    if (uOpacity < 1.0) {
        float edge = pow(1.0 - abs(dot(normal, viewDir)), 4.0);
        opacity = min(opacity + 0.30 * edge, 0.8);
    }
    fragColor = vec4(pow(mapped, vec3(1.0 / 2.2)), opacity);
}
)";

const char* beamVertex = R"(#version 330 core
uniform mat4 uViewProjection;
uniform vec3 uStart;
uniform vec3 uEnd;
uniform vec3 uSide;
out float vAcross;

void main()
{
    const vec2 corners[4] = vec2[4](vec2(0.0, -1.0), vec2(0.0, 1.0),
                                   vec2(1.0, -1.0), vec2(1.0, 1.0));
    vec2 corner = corners[gl_VertexID];
    vec3 world = mix(uStart, uEnd, corner.x) + uSide * corner.y;
    vAcross = corner.y;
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
    fragColor = vec4(mix(uColor, vec3(peak), 0.27 * core),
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

} // namespace

Renderer::~Renderer()
{
    glDeleteTextures(1, &shadowMap_);
    glDeleteFramebuffers(1, &shadowFramebuffer_);
    glDeleteBuffers(1, &vertexBuffer_);
    glDeleteVertexArrays(1, &vertexArray_);
    glDeleteProgram(shadowProgram_);
    glDeleteProgram(beamProgram_);
    glDeleteProgram(boxProgram_);
}

void Renderer::initialize()
{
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
                    boxUniform("uBeamSpotCenter"), boxUniform("uBeamSpotNormal"), boxUniform("uBeamSpotColor")};
    beamUniforms_ = {beamUniform("uViewProjection"), beamUniform("uStart"), beamUniform("uEnd"),
                     beamUniform("uSide"), beamUniform("uColor")};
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
                    glm::vec3 eye, int width, int height) const
{
    std::array<glm::mat4, maxSpots> lightViewProjection{};
    std::array<glm::vec4, maxSpots> spotPositions{}, spotDirections{}, spotColors{};
    std::array<float, maxSpots> spotRange{};
    const int spotCount = std::min(static_cast<int>(scene.spotLights.size()), maxSpots);
    for (int i = 0; i < spotCount; ++i) {
        const SpotLight& spot = scene.spotLights[i];
        const auto projection = glm::perspective(spot.outerAngle * 2.0f, 1.0f, 0.16f, spot.source.range);
        const auto view = glm::lookAt(spot.source.position, spot.target, glm::vec3(0, 1, 0));
        lightViewProjection[i] = projection * view;
        spotPositions[i] = {spot.source.position, spot.source.strength};
        spotDirections[i] = {glm::normalize(spot.target - spot.source.position), glm::cos(spot.outerAngle)};
        spotColors[i] = {spot.source.color, glm::cos(spot.innerAngle)};
        spotRange[i] = spot.source.range;
        drawShadowMap(scene, lightViewProjection[i], i);
    }

    glViewport(0, 0, width, height);
    glClearColor(0.07f, 0.10f, 0.13f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
    glUseProgram(boxProgram_);
    glBindVertexArray(vertexArray_);

    glUniformMatrix4fv(boxUniforms_.viewProjection, 1, GL_FALSE, glm::value_ptr(viewProjection));
    glUniform3fv(boxUniforms_.eye, 1, glm::value_ptr(eye));
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D_ARRAY, shadowMap_);
    glUniform1i(boxUniforms_.shadowMap, 0);
    glUniform1i(boxUniforms_.spotCount, spotCount);
    glUniformMatrix4fv(boxUniforms_.lightViewProjection, spotCount, GL_FALSE, glm::value_ptr(lightViewProjection[0]));
    glUniform4fv(boxUniforms_.spotPositions, spotCount, glm::value_ptr(spotPositions[0]));
    glUniform4fv(boxUniforms_.spotDirections, spotCount, glm::value_ptr(spotDirections[0]));
    glUniform4fv(boxUniforms_.spotColors, spotCount, glm::value_ptr(spotColors[0]));
    glUniform1fv(boxUniforms_.spotRange, spotCount, spotRange.data());
    const BeamSpot spot = scene.filterSpot.value_or(BeamSpot{glm::vec3(0), glm::vec3(0), glm::vec3(0)});
    glUniform3fv(boxUniforms_.beamSpotCenter, 1, glm::value_ptr(spot.center));
    glUniform3fv(boxUniforms_.beamSpotNormal, 1, glm::value_ptr(spot.normal));
    glUniform3fv(boxUniforms_.beamSpotColor, 1, glm::value_ptr(spot.color));
    std::array<glm::vec4, 12> lightPositions{};
    std::array<glm::vec4, 12> lightColors{};
    const auto lightCount = std::min(scene.lights.size(), lightPositions.size());
    for (std::size_t i = 0; i < lightCount; ++i) {
        lightPositions[i] = {scene.lights[i].position, scene.lights[i].strength};
        lightColors[i] = {scene.lights[i].color, scene.lights[i].range};
    }
    glUniform1i(boxUniforms_.lightCount, static_cast<GLint>(lightCount));
    glUniform4fv(boxUniforms_.lightPositions, static_cast<GLsizei>(lightCount), glm::value_ptr(lightPositions[0]));
    glUniform4fv(boxUniforms_.lightColors, static_cast<GLsizei>(lightCount), glm::value_ptr(lightColors[0]));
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
    const bool firstPerson = scene.player && glm::distance(scene.player->eye, eye) < 0.30f;
    drawPlayerParts(scene, [&](const glm::mat4& pose, const PlayerPart& part) {
        if (!firstPerson || part.lowerBody) {
            Box suit{{}, part.size, part.color};
            suit.roughness = 0.74f;
            drawMesh(suit, pose, cubeVertexCount + bevelVertexCount_, sphereVertexCount_);
        }
    });

    // Test against the opaque geometry, but preserve its depth for subsequent beams.
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    glDepthMask(GL_FALSE);
    glUseProgram(beamProgram_);
    glUniformMatrix4fv(beamUniforms_.viewProjection, 1, GL_FALSE, glm::value_ptr(viewProjection));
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
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    glBindVertexArray(0);
}
