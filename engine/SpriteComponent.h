#pragma once

#include <string>
#include <vector>

#include "MathUtil.h"
#include "SpriteManager.h"

namespace ECSEngine {

/** Sprite bounds are entity-relative. A parallaxFactor of 1 follows the world
 * camera normally; 0 pins the sprite to the camera. Animation IDs refer to
 * frames registered in the same scene's SpriteManager. */
struct SpriteComponent {
    SpriteID textureID = 0;
    Rect bounds{};
    bool worldSpace = true;
    int layer = 0;
    std::string shaderName;
    float parallaxFactor = 1.0f;
    // Horizontal and vertical parallax can differ. Background layers use 0 for
    // Y so the sky/hills/ground bands stay pinned vertically while the camera
    // scrolls, while still easing horizontally behind the world.
    float parallaxFactorY = 1.0f;
    bool flipX = false;
    SpriteID idleTextureID = 0;
    bool animationEnabled = true;
    std::vector<SpriteID> animationFrames;
    unsigned int framesPerAnimationFrame = 8;
    unsigned int animationTicks = 0;
    std::size_t animationFrameIndex = 0;
};

} // namespace ECSEngine
