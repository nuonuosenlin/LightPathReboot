#pragma once

#include "scene.hpp"

#include <glm/mat4x4.hpp>
#include <glm/vec4.hpp>
#include <array>
#include <filesystem>

class Renderer {
public:
    // F3 through F7: materials, SSAO, PCSS, sky probe and FXAA.
    std::array<bool,5> effects{true,true,true,true,true};
    Renderer() = default;
    ~Renderer();
    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;

    void initialize(const std::filesystem::path& materials);
    void draw(const Scene& scene, const glm::mat4& viewProjection,
              glm::vec3 eye, int width, int height, float time = 0);

private:
    static constexpr std::size_t mirrorTargetCount = 3;
    using MirrorFaces = std::array<const Box*, mirrorTargetCount>;
    struct Lighting;

    unsigned int sky_ = 0, dust_ = 0, finish_ = 0;
    unsigned int hdrFbo_ = 0, hdr_ = 0, depth_ = 0;
    std::array<unsigned int,3> maps_{};
    unsigned int rawDepthSampler_=0, environment_=0, postFbo_=0, display_=0, aa_=0;
    void loadMaterials(const std::filesystem::path& folder);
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
    std::array<unsigned int, mirrorTargetCount + 3> reflectionTextures_{};
    int reflectionWidth_ = 0;
    int reflectionHeight_ = 0;
    int bevelVertexCount_ = 0;
    int sphereVertexCount_ = 0;

    struct BoxUniforms {
        int model, normalMatrix, viewProjection, eye, color, emission, tiled, opacity, roughness, metalness;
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
