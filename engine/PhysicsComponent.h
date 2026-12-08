#pragma once

namespace ECSEngine {

struct PhysicsComponent {
    float rotation = 0.0f;          // Radians, clockwise in screen coordinates
    float restitution = 0.72f;      // Fraction of normal speed retained after a bounce
    float surfaceFriction = 0.995f; // Tangential speed retained per contact frame
    int impactSoundCooldownFrames = 0;
};

}  // namespace ECSEngine
