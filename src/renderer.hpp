#pragma once

#include "scene.hpp"

#include <glm/mat4x4.hpp>

class Renderer {
public:
    Renderer() = default;
    ~Renderer();
    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;

    void initialize();
    void draw(const Scene& scene, const glm::mat4& viewProjection,
              glm::vec3 eye, int width, int height) const;

private:
    unsigned int boxProgram_ = 0;
    unsigned int beamProgram_ = 0;
    unsigned int shadowProgram_ = 0;
    unsigned int vertexArray_ = 0;
    unsigned int vertexBuffer_ = 0;
    unsigned int shadowFramebuffer_ = 0;
    unsigned int shadowMap_ = 0;
    int bevelVertexCount_ = 0;
    int sphereVertexCount_ = 0;

    struct BoxUniforms {
        int model, normalMatrix, viewProjection, eye, color, emission, tiled, opacity, roughness, metalness;
        int lightCount, lightPositions, lightColors;
        int shadowMap, spotCount, lightViewProjection, spotPositions, spotDirections, spotColors, spotRange;
        int beamSpotCenter, beamSpotNormal, beamSpotColor;
    };
    struct BeamUniforms {
        int viewProjection, start, end, side, color;
    };
    struct ShadowUniforms {
        int model, lightViewProjection;
    };
    BoxUniforms boxUniforms_{};
    BeamUniforms beamUniforms_{};
    ShadowUniforms shadowUniforms_{};

    void drawShadowMap(const Scene& scene, const glm::mat4& lightViewProjection, int layer) const;
};
