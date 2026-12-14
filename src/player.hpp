#pragma once

#include <glm/vec3.hpp>
#include <array>

namespace lab {
inline constexpr float eyeHeight = 1.62f;
inline constexpr float playerHeight = 1.78f;
inline constexpr float playerRadius = 0.28f;
}

struct PlayerPose {
    glm::vec3 eye;
    float yaw = 0.0f;

    glm::vec3 feet() const { return {eye.x, eye.y - lab::eyeHeight, eye.z}; }
};

// One shape of the player silhouette. "size" is the full extent along each axis,
// so the renderer scales a unit sphere or unit cube by it and the ray test divides
// by it. Ellipsoids suit the rounded body parts (head, hair, scarf, shoes); the
// beveled box suits the coat, whose outline is a long straight column. Parts with
// lowerBody set are also drawn in first person, which is how the coat, the trousers
// and the sneakers stay visible when looking down.
struct PlayerPart {
    glm::vec3 center;
    glm::vec3 size;
    glm::vec3 color;
    bool lowerBody = false;
    float roughness = 0.80f;
    bool roundedBox = false;
};

// Winter outfit from the reference sheet: dark brown chin-length bob, black long
// coat, brick red scarf and white sneakers. The character faces -Z, the direction
// the shoe toes and the scarf tail point.
inline constexpr glm::vec3 skinColor{0.585f, 0.425f, 0.352f};
inline constexpr glm::vec3 noseColor{0.520f, 0.372f, 0.302f};
inline constexpr glm::vec3 hairColor{0.048f, 0.026f, 0.015f};
inline constexpr glm::vec3 coatColor{0.008f, 0.007f, 0.009f};
inline constexpr glm::vec3 trouserColor{0.013f, 0.012f, 0.015f};
inline constexpr glm::vec3 scarfColor{0.330f, 0.046f, 0.033f};
inline constexpr glm::vec3 shoeColor{0.740f, 0.735f, 0.722f};
inline constexpr glm::vec3 eyeWhiteColor{0.700f, 0.678f, 0.665f};
// A warm very dark brown, not black: against a pure black iris the pale rim reads as
// the metal ring of a goggle. The reference sheet's eyes are dark brown.
inline constexpr glm::vec3 eyeColor{0.070f, 0.040f, 0.026f};
inline constexpr glm::vec3 sparkColor{0.960f, 0.950f, 0.940f};
inline constexpr glm::vec3 browColor{0.055f, 0.030f, 0.017f};
inline constexpr glm::vec3 mouthColor{0.330f, 0.108f, 0.108f};
inline constexpr glm::vec3 lashColor{0.030f, 0.018f, 0.013f};
inline constexpr glm::vec3 buttonColor{0.055f, 0.052f, 0.058f};

// Two rules keep this readable from outside:
//  * the coat is a single unbroken beveled column, because a yoke-plus-body split
//    leaves a seam across the chest and a stack of spheres beads;
//  * the sleeves sit outside the coat's silhouette, so they read as arms instead of
//    melting into one wide slab. The scarf sits in front of the coat, and the coat
//    starts below the chin so the scarf collar and the neck stay visible.
// The outer coat column is not a first-person part (it would fill the screen); the
// inset skirt below carries the coat into the first-person view instead.
inline constexpr PlayerPart playerParts[] = {
    // Skin head, then the bob shell and the two side locks. The face is narrower than the
    // hair shell around it, which is what gives the bob its silhouette; a head as wide as
    // the hair reads as a helmet with a slit in it.
    {{0, 1.572f, -0.010f}, {0.266f, 0.326f, 0.298f}, skinColor},
    // The bob is ONE ellipsoid, and the hairline is not modelled at all - it is simply
    // where this shell's front surface crosses the face's. Every attempt to add a fringe
    // as a second part failed for the same reason: a separate slab or lens laid over the
    // forehead shows its own lower rim and reads as a brim, a plank or a roll under a hat,
    // because a second surface in front of the first always has an edge somewhere.
    //
    // The crossing has to be a real intersection, not a grazing one. If the shell's centre
    // sits near the hairline, its front surface is nearly parallel to the face's there, and
    // the boundary degenerates into a jagged staircase on the 16-segment sphere. Raising the
    // shell's centre well above the hairline makes its front recede steeply downwards, so
    // the two surfaces meet at a clear angle and the hairline is a smooth curve that also
    // dips at the temples, which is what bangs do.
    {{0, 1.640f, 0.002f}, {0.308f, 0.352f, 0.316f}, hairColor, false, 0.82f},
    // Side locks hang past the cheeks; keep them shallow or they read as earmuffs.
    {{-0.148f, 1.500f, -0.010f}, {0.062f, 0.340f, 0.250f}, hairColor, false, 0.82f},
    {{0.148f, 1.500f, -0.010f}, {0.062f, 0.340f, 0.250f}, hairColor, false, 0.82f},
    // Eyes are the chibi focal point and they are a single dark almond each, with the
    // catchlights doing all the talking. A pale sclera with a dark iris inside it was
    // tried at every rim width and failed the same way each time: any even ring of white
    // around a dark disc reads as the bezel of a goggle lens, not as an eye. The
    // reference sheet's eyes are dark all the way out anyway, so no rim is the accurate
    // shape as well as the readable one.
    // One brow per eye, not an arc of segments: three capsules in a row read as a chain
    // of lumps at any overlap. Gloss stays off both - a specular bead on a 7 mm capsule
    // is what turned the first pair into plastic sausages.
    {{-0.058f, 1.596f, -0.140f}, {0.056f, 0.007f, 0.004f}, browColor, false, 1.0f},
    {{0.058f, 1.596f, -0.140f}, {0.056f, 0.007f, 0.004f}, browColor, false, 1.0f},
    // The eye is nearly flush - a shallow almond pressed into the face, so only its front
    // cap shows; anything with real depth pops out as a lens. It is also matte: a glossy
    // iris smears a specular lobe across its convex face and turns into a caramel egg.
    {{-0.058f, 1.536f, -0.142f}, {0.078f, 0.090f, 0.005f}, eyeColor, false, 0.92f},
    {{0.058f, 1.536f, -0.142f}, {0.078f, 0.090f, 0.005f}, eyeColor, false, 0.92f},
    // A big catchlight high on the inner side and a small one low and outer - the pair is
    // what makes a flat dark almond read as a wet, alive eye instead of a hole.
    {{-0.070f, 1.548f, -0.145f}, {0.017f, 0.017f, 0.005f}, sparkColor, false, 0.34f},
    {{0.070f, 1.548f, -0.145f}, {0.017f, 0.017f, 0.005f}, sparkColor, false, 0.34f},
    {{-0.046f, 1.514f, -0.145f}, {0.009f, 0.009f, 0.005f}, sparkColor, false, 0.30f},
    {{0.046f, 1.514f, -0.145f}, {0.009f, 0.009f, 0.005f}, sparkColor, false, 0.30f},
    // Nose and mouth stay a hair proud of the surface and only a tone away from the
    // skin, otherwise they cast a hard shadow and read as a floating mole and line.
    {{0, 1.512f, -0.150f}, {0.013f, 0.014f, 0.007f}, noseColor, false, 0.80f},
    {{0, 1.482f, -0.138f}, {0.036f, 0.011f, 0.009f}, mouthColor, false, 0.62f},
    // Scarf: the collar wraps under the chin, and a flat tail hangs on the coat front.
    {{0, 1.396f, -0.036f}, {0.216f, 0.096f, 0.226f}, scarfColor, false, 0.88f},
    {{-0.040f, 1.330f, -0.108f}, {0.104f, 0.072f, 0.062f}, scarfColor, false, 0.88f},
    {{-0.030f, 1.258f, -0.120f}, {0.080f, 0.196f, 0.040f}, scarfColor, false, 0.88f, true},
    // Coat: one column from the shoulders to below the knee. Wool is matte, so the
    // roughness stays high; anything glossier picks up the sunset and turns the black
    // coat a milky brown from behind.
    {{0, 0.860f, 0}, {0.262f, 0.990f, 0.234f}, coatColor, false, 0.88f, true},
    // Lapels framing the scarf, and a row of buttons down the front placket. Both sit
    // a few millimetres proud of the coat so the light catches their edges.
    {{-0.084f, 1.336f, -0.110f}, {0.086f, 0.150f, 0.026f}, coatColor, false, 0.52f, true},
    {{0.084f, 1.336f, -0.110f}, {0.086f, 0.150f, 0.026f}, coatColor, false, 0.52f, true},
    {{0, 1.036f, -0.117f}, {0.020f, 0.020f, 0.014f}, buttonColor, false, 0.44f},
    {{0, 0.926f, -0.117f}, {0.020f, 0.020f, 0.014f}, buttonColor, false, 0.44f},
    {{0, 0.816f, -0.117f}, {0.020f, 0.020f, 0.014f}, buttonColor, false, 0.44f},
    {{0, 0.706f, -0.117f}, {0.020f, 0.020f, 0.014f}, buttonColor, false, 0.44f},
    {{0, 0.596f, -0.117f}, {0.020f, 0.020f, 0.014f}, buttonColor, false, 0.44f},
    // Shoulders rounded inside the coat silhouette so its top is not a square edge.
    {{-0.074f, 1.336f, 0}, {0.120f, 0.124f, 0.198f}, coatColor, false, 0.88f},
    {{0.074f, 1.336f, 0}, {0.120f, 0.124f, 0.198f}, coatColor, false, 0.88f},
    {{0, 1.328f, 0}, {0.164f, 0.116f, 0.202f}, coatColor, false, 0.88f},
    // Sleeves hang just outside the coat edge, hands under the cuffs. They start below
    // the shoulder cap so the coat's top edge stays one straight line.
    {{-0.160f, 1.112f, 0}, {0.070f, 0.420f, 0.106f}, coatColor, false, 0.88f, true},
    {{0.160f, 1.112f, 0}, {0.070f, 0.420f, 0.106f}, coatColor, false, 0.88f, true},
    // Hands tuck just under the cuffs and stay inside the sleeve silhouette, otherwise
    // they read as two pale balls floating beside the coat.
    {{-0.158f, 0.892f, -0.012f}, {0.052f, 0.062f, 0.056f}, skinColor, false, 0.74f},
    {{0.158f, 0.892f, -0.012f}, {0.052f, 0.062f, 0.056f}, skinColor, false, 0.74f},
    // The coat again, inset and knee-down, purely so first person shows its hem.
    {{0, 0.560f, 0}, {0.252f, 0.420f, 0.198f}, coatColor, true, 0.88f, true},
    // Trouser legs below the hem, then the white sneakers.
    {{-0.064f, 0.250f, 0}, {0.106f, 0.380f, 0.118f}, trouserColor, true, 0.86f, true},
    {{0.064f, 0.250f, 0}, {0.106f, 0.380f, 0.118f}, trouserColor, true, 0.86f, true},
    {{-0.068f, 0.038f, -0.032f}, {0.112f, 0.074f, 0.202f}, shoeColor, true, 0.52f},
    {{0.068f, 0.038f, -0.032f}, {0.112f, 0.074f, 0.202f}, shoeColor, true, 0.52f},
};
