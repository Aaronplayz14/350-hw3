#pragma once

namespace ECSEngine {

struct PhysicsComponent {
    float rotation = 0.0f;          // Radians; ball shader split angle (positive is CCW on screen)
    float restitution = 0.3f;      // Fraction of normal speed retained after a bounce
    float surfaceFriction = 0.995f; // Tangential speed retained per contact frame
    int impactSoundCooldownFrames = 0;
};

}  // namespace ECSEngine
