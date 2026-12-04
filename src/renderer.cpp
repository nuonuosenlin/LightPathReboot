#include "renderer.hpp"

#include <glad/gl.h>
#include <glm/geometric.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <glm/trigonometric.hpp>
#include <algorithm>
#include <array>
#include <cstddef>
#include <stdexcept>
#include <string>

namespace {

constexpr int shadowSize = 2048;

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
uniform int uLightCount;
uniform vec4 uLightPositions[8];
uniform vec3 uLightColors[8];
uniform sampler2DShadow uShadowMap;
uniform mat4 uLightViewProjection;
uniform vec4 uKeyPosition;
uniform vec3 uKeyDirection;
uniform vec3 uKeyColor;
uniform vec2 uKeyCone;

vec3 evaluateLight(vec3 normal, vec3 viewDir, vec3 lightDir, vec3 color)
{
    float diffuse = max(dot(normal, lightDir), 0.0);
    vec3 halfway = lightDir + viewDir;
    halfway *= inversesqrt(max(dot(halfway, halfway), 0.0001));
    float specular = pow(max(dot(normal, halfway), 0.0), 38.0);
    return diffuse * (color + vec3(0.16 * specular));
}

float shadowVisibility(vec3 normal)
{
    vec4 lightClip = uLightViewProjection * vec4(vPosition + normal * 0.014, 1.0);
    vec3 projected = lightClip.xyz / lightClip.w * 0.5 + 0.5;
    vec2 texel = 1.0 / vec2(textureSize(uShadowMap, 0));
    float reference = projected.z - 0.00015;
    float visibility = 0.0;
    for (int y = -1; y <= 1; ++y) {
        for (int x = -1; x <= 1; ++x) {
            visibility += texture(uShadowMap, vec3(projected.xy + vec2(x, y) * texel * 1.5, reference));
        }
    }
    return visibility / 9.0;
}

void main()
{
    vec3 normal = normalize(vNormal);
    vec3 viewDir = normalize(uEye - vPosition);
    vec3 color = uColor;
    if (uTiled && normal.y > 0.5) {
        vec2 uv = vPosition.xz / 1.36;
        vec2 edge = abs(fract(uv - 0.5) - 0.5);
        vec2 aa = fwidth(uv);
        vec2 seam = 1.0 - smoothstep(vec2(0.014) - aa, vec2(0.014) + aa, edge);
        float variation = fract(sin(dot(floor(uv), vec2(127.1, 311.7))) * 43758.5453);
        color *= (0.91 + variation * 0.14) * mix(1.0, 0.55, max(seam.x, seam.y));
    }

    vec3 lighting = color * mix(vec3(0.076, 0.084, 0.105), vec3(0.145, 0.17, 0.21),
                                normal.y * 0.5 + 0.5);
    for (int i = 0; i < uLightCount; ++i) {
        vec3 delta = uLightPositions[i].xyz - vPosition;
        float distanceSquared = max(dot(delta, delta), 0.01);
        vec3 lightDir = delta * inversesqrt(distanceSquared);
        float power = uLightPositions[i].w / (1.0 + 0.54 * distanceSquared);
        lighting += uLightColors[i] * power * evaluateLight(normal, viewDir, lightDir, color);
    }

    vec3 toKey = uKeyPosition.xyz - vPosition;
    float keyDistanceSquared = max(dot(toKey, toKey), 0.01);
    vec3 keyDir = toKey * inversesqrt(keyDistanceSquared);
    float cone = smoothstep(uKeyCone.x, uKeyCone.y, dot(-keyDir, uKeyDirection));
    if (cone > 0.0 && dot(normal, keyDir) > 0.0) {
        float power = cone * uKeyPosition.w / (1.0 + 0.34 * keyDistanceSquared);
        lighting += uKeyColor * (power * shadowVisibility(normal))
                  * evaluateLight(normal, viewDir, keyDir, color);
    }
    lighting += uEmission * uColor;

    float fog = 1.0 - exp(-0.006 * length(uEye - vPosition));
    lighting = mix(lighting, vec3(0.025, 0.037, 0.055), fog);
    // ACES tone-curve approximation by Krzysztof Narkowicz (CC0).
    vec3 mapped = clamp((lighting * (2.51 * lighting + 0.03))
                       / (lighting * (2.43 * lighting + 0.59) + 0.14), 0.0, 1.0);
    fragColor = vec4(pow(mapped, vec3(1.0 / 2.2)), 1.0);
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
    fragColor = vec4(mix(uColor, vec3(0.91, 0.99, 1.0), 0.68 * core),
                     0.70 * core + 0.26 * halo);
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

std::array<Vertex, 36> makeCube()
{
    constexpr std::array<glm::vec3, 6> normals = {{
        {1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1},
    }};
    constexpr std::array<int, 6> indices = {0, 1, 2, 0, 2, 3};
    std::array<Vertex, 36> vertices{};
    std::size_t next = 0;
    for (glm::vec3 normal : normals) {
        const glm::vec3 axis = normal.y == 0.0f ? glm::vec3(0, 1, 0) : glm::vec3(0, 0, 1);
        const glm::vec3 tangent = glm::cross(axis, normal) * 0.5f;
        const glm::vec3 bitangent = glm::cross(normal, tangent);
        const glm::vec3 center = normal * 0.5f;
        const std::array<glm::vec3, 4> corners = {
            center - tangent - bitangent, center + tangent - bitangent,
            center + tangent + bitangent, center - tangent + bitangent,
        };
        for (int index : indices) {
            vertices[next++] = {corners[index], normal};
        }
    }
    return vertices;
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
                    boxUniform("uLightCount"), boxUniform("uLightPositions[0]"), boxUniform("uLightColors[0]"),
                    boxUniform("uShadowMap"), boxUniform("uLightViewProjection"), boxUniform("uKeyPosition"),
                    boxUniform("uKeyDirection"), boxUniform("uKeyColor"), boxUniform("uKeyCone")};
    beamUniforms_ = {beamUniform("uViewProjection"), beamUniform("uStart"), beamUniform("uEnd"),
                     beamUniform("uSide"), beamUniform("uColor")};
    shadowUniforms_ = {glGetUniformLocation(shadowProgram_, "uModel"),
                       glGetUniformLocation(shadowProgram_, "uLightViewProjection")};

    const auto vertices = makeCube();
    glGenVertexArrays(1, &vertexArray_);
    glGenBuffers(1, &vertexBuffer_);
    glBindVertexArray(vertexArray_);
    glBindBuffer(GL_ARRAY_BUFFER, vertexBuffer_);
    glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices.data(), GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex),
                          reinterpret_cast<void*>(offsetof(Vertex, position)));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex),
                          reinterpret_cast<void*>(offsetof(Vertex, normal)));
    glBindVertexArray(0);

    glGenTextures(1, &shadowMap_);
    glBindTexture(GL_TEXTURE_2D, shadowMap_);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, shadowSize, shadowSize,
                 0, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);
    constexpr GLfloat border[] = {1, 1, 1, 1};
    glTexParameterfv(GL_TEXTURE_2D, GL_TEXTURE_BORDER_COLOR, border);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_FUNC, GL_LEQUAL);
    glBindTexture(GL_TEXTURE_2D, 0);

    glGenFramebuffers(1, &shadowFramebuffer_);
    glBindFramebuffer(GL_FRAMEBUFFER, shadowFramebuffer_);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, shadowMap_, 0);
    glDrawBuffer(GL_NONE);
    glReadBuffer(GL_NONE);
    const GLenum status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    if (status != GL_FRAMEBUFFER_COMPLETE) {
        throw std::runtime_error("Could not create the shadow map framebuffer: " + std::to_string(status));
    }
}

void Renderer::drawShadowMap(const Scene& scene, const glm::mat4& lightViewProjection) const
{
    glBindFramebuffer(GL_FRAMEBUFFER, shadowFramebuffer_);
    glViewport(0, 0, shadowSize, shadowSize);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
    glClear(GL_DEPTH_BUFFER_BIT);
    glUseProgram(shadowProgram_);
    glBindVertexArray(vertexArray_);
    glUniformMatrix4fv(shadowUniforms_.lightViewProjection, 1, GL_FALSE, glm::value_ptr(lightViewProjection));
    for (const Box& box : scene.boxes) {
        const auto model = glm::scale(boxPose(box), box.size);
        glUniformMatrix4fv(shadowUniforms_.model, 1, GL_FALSE, glm::value_ptr(model));
        glDrawArrays(GL_TRIANGLES, 0, 36);
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void Renderer::draw(const Scene& scene, const glm::mat4& viewProjection,
                    glm::vec3 eye, int width, int height) const
{
    const SpotLight& key = scene.keyLight;
    const auto lightProjection = glm::perspective(key.outerAngle * 2.0f, 1.0f, 0.26f, 24.0f);
    const auto lightView = glm::lookAt(key.source.position, key.target, glm::vec3(0, 1, 0));
    const glm::mat4 lightViewProjection = lightProjection * lightView;
    drawShadowMap(scene, lightViewProjection);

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
    glBindTexture(GL_TEXTURE_2D, shadowMap_);
    glUniform1i(boxUniforms_.shadowMap, 0);
    glUniformMatrix4fv(boxUniforms_.lightViewProjection, 1, GL_FALSE, glm::value_ptr(lightViewProjection));
    glUniform4fv(boxUniforms_.keyPosition, 1, glm::value_ptr(glm::vec4(key.source.position, key.source.strength)));
    glUniform3fv(boxUniforms_.keyDirection, 1, glm::value_ptr(glm::normalize(key.target - key.source.position)));
    glUniform3fv(boxUniforms_.keyColor, 1, glm::value_ptr(key.source.color));
    glUniform2f(boxUniforms_.keyCone, glm::cos(key.outerAngle), glm::cos(key.innerAngle));
    std::array<glm::vec4, 8> lightPositions{};
    std::array<glm::vec3, 8> lightColors{};
    const auto lightCount = std::min(scene.lights.size(), lightPositions.size());
    for (std::size_t i = 0; i < lightCount; ++i) {
        lightPositions[i] = {scene.lights[i].position, scene.lights[i].strength};
        lightColors[i] = scene.lights[i].color;
    }
    glUniform1i(boxUniforms_.lightCount, static_cast<GLint>(lightCount));
    glUniform4fv(boxUniforms_.lightPositions, static_cast<GLsizei>(lightCount), glm::value_ptr(lightPositions[0]));
    glUniform3fv(boxUniforms_.lightColors, static_cast<GLsizei>(lightCount), glm::value_ptr(lightColors[0]));
    for (const Box& box : scene.boxes) {
        const auto rotation = boxPose(box);
        const auto model = glm::scale(rotation, box.size);
        // The inverse transpose of R*S equals R*inverse(S) for this box transform.
        const glm::mat3 normalMatrix = glm::mat3(glm::scale(rotation, 1.0f / box.size));
        glUniformMatrix4fv(boxUniforms_.model, 1, GL_FALSE, glm::value_ptr(model));
        glUniformMatrix3fv(boxUniforms_.normalMatrix, 1, GL_FALSE, glm::value_ptr(normalMatrix));
        glUniform3fv(boxUniforms_.color, 1, glm::value_ptr(box.color));
        glUniform1f(boxUniforms_.emission, box.emission);
        glUniform1i(boxUniforms_.tiled, box.tiled);
        glDrawArrays(GL_TRIANGLES, 0, 36);
    }
    glBindTexture(GL_TEXTURE_2D, 0);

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
        side = glm::normalize(side) * 0.17f;
        glUniform3fv(beamUniforms_.start, 1, glm::value_ptr(beam.start));
        glUniform3fv(beamUniforms_.end, 1, glm::value_ptr(beam.end));
        glUniform3fv(beamUniforms_.side, 1, glm::value_ptr(side));
        glUniform3fv(beamUniforms_.color, 1, glm::value_ptr(beam.color));
        glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    }
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    glBindVertexArray(0);
}
