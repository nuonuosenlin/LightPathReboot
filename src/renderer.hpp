#pragma once

#include "scene.hpp"

#include <glm/mat4x4.hpp>
#include <glm/vec4.hpp>
#include <array>

class Renderer {
public:
    Renderer() = default;
    ~Renderer();
    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;

    void initialize();
    void draw(const Scene& scene, const glm::mat4& viewProjection,
              glm::vec3 eye, int width, int height, float time = 0);

private:
    static constexpr std::size_t mirrorTargetCount = 2;
    using MirrorFaces = std::array<const Box*, mirrorTargetCount>;
    struct Lighting;

    unsigned int sky_ = 0, dust_ = 0, finish_ = 0;
    unsigned int hdrFbo_ = 0, hdr_ = 0, depth_ = 0;
    int hdrWidth_ = 0, hdrHeight_ = 0;
    void resizeHDR(int width, int height);
    unsigned int boxProgram_ = 0;
    unsigned int beamProgram_ = 0;
    unsigned int shadowProgram_ = 0;
    unsigned int vertexArray_ = 0;
    unsigned int vertexBuffer_ = 0;
    unsigned int shadowFramebuffer_ = 0;
    unsigned int shadowMap_ = 0;
    unsigned int reflectionFramebuffer_ = 0;
    unsigned int reflectionDepth_ = 0;
    std::array<unsigned int, mirrorTargetCount + 2> reflectionTextures_{};
    int reflectionWidth_ = 0;
    int reflectionHeight_ = 0;
    int bevelVertexCount_ = 0;
    int sphereVertexCount_ = 0;

    struct BoxUniforms {
        int model, normalMatrix, viewProjection, eye, color, emission, tiled, opacity, roughness, metalness;
        int detail;
        int lightCount, lightPositions, lightColors;
        int shadowMap, spotCount, lightViewProjection, spotPositions, spotDirections, spotColors, spotRange;
        int beamSpotCenter, beamSpotNormal, beamSpotColor;
        int clipPlane, mirrorTexture, mirrorNormal, viewportSize;
    };
    struct BeamUniforms {
        int viewProjection, start, end, side, color, clipPlane;
    };
    struct ShadowUniforms {
        int model, lightViewProjection;
    };
    BoxUniforms boxUniforms_{};
    BeamUniforms beamUniforms_{};
    ShadowUniforms shadowUniforms_{};

    void drawShadowMap(const Scene& scene, const glm::mat4& lightViewProjection, int layer) const;
    void resizeReflectionTargets(int width, int height);
    void drawView(const Scene& scene, const Lighting& lighting, const glm::mat4& viewProjection,
                  glm::vec3 eye, int width, int height, const MirrorFaces& mirrorFaces,
                  std::optional<glm::vec4> clipPlane = std::nullopt) const;
};
