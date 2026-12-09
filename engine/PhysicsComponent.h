#pragma once

namespace ECSEngine {

struct PhysicsComponent {
    float rotation = 0.0f;          // Radians; ball shader split angle (positive is CCW on screen)
    float restitution = 0.5f;      // Fraction of normal speed retained after a bounce
    // TEMP (Aaron's code from the previous conflict; main's value above stays active):
    // float rotation = 0.0f; // Radians, clockwise in screen coordinates
    // float restitution = 0.4f;
    // Earlier Aaron tuning from that change: float restitution = 0.3f;
    float surfaceFriction = 0.995f; // Tangential speed retained per contact frame
    int impactSoundCooldownFrames = 0;
};

}  // namespace ECSEngine
