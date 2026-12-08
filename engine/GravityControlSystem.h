#pragma once

#include "SystemComponents.h"

#include "Scene.h"
#include "GravityComponent.h"
#include "Keyboard.h"

#include <cmath>
#include <string>

namespace ECSEngine {

// The design uses two fixed tilt strengths around the neutral, downward
// gravity direction. The brief gives ranges, so these values sit comfortably
// inside the requested ranges.
constexpr float kSlightGravityTiltRadians = 0.261799388f; // 15 degrees
constexpr float kHardGravityTiltRadians = 0.610865235f;   // 35 degrees
constexpr float kDefaultGravityMagnitude = 0.45f;

template <typename... Components>
class GravityControlSystem : public System<Components...> {
public:
    const std::string& GetName() const override {
        static const std::string name("GravityControlSystem");
        return name;
    }

    tSystemReturn Run(EngineView<Components...>* engine, SceneView<Components...>* scene) override {
        auto& entities = scene->GetEntityManager();

        for (auto it = entities.begin(); it != entities.end(); ++it) {
            if (!it->IsValid()) continue;

            const EntityID id = it->GetID();
            if (!entities.template HasComponent<InputComponent>(id) ||
                !entities.template HasComponent<GravityComponent>(id)) {
                continue;
            }

            const auto& input = entities.template GetComponent<InputComponent>(id);
            auto& gravity = entities.template GetComponent<GravityComponent>(id);

            const bool left = input.keydown[Key::Left];
            const bool right = input.keydown[Key::Right];
            const bool hardTilt = input.keydown[Key::Space];

            // Play the speed-tier sound on the frame the tilt is engaged:
            // slight tilt (arrow only) = midspeed, hard tilt (Space + arrow)
            // = fastspeed. Releasing a key or holding the same tilt is silent.
            const bool directionHeld = left != right;
            const bool freshDirection = (left && !input.lastKeydown[Key::Left]) ||
                                        (right && !input.lastKeydown[Key::Right]);
            const bool freshHardTilt = hardTilt && !input.lastKeydown[Key::Space];
            if (directionHeld && (freshDirection || freshHardTilt)) {
                PlaySoundIfPresent(engine, hardTilt ? "fastspeed" : "midspeed");
            }

            float angle = 0.0f;
            if (left != right) {
                const float tilt = hardTilt ? kHardGravityTiltRadians
                                            : kSlightGravityTiltRadians;
                angle = left ? -tilt : tilt;
            }

            const float magnitude = std::sqrt(
                gravity.acceleration.x * gravity.acceleration.x +
                gravity.acceleration.y * gravity.acceleration.y);
            const float strength = magnitude > 0.0f ? magnitude : kDefaultGravityMagnitude;
            gravity.acceleration.x = strength * std::sin(angle);
            gravity.acceleration.y = strength * std::cos(angle);
        }

        return kContinue;
    }

private:
    static void PlaySoundIfPresent(EngineView<Components...>* engine, const std::string& name) {
        if (engine == nullptr) return;
        SoundManager& sounds = engine->GetSoundManager();
        if (sounds.HasSound(name)) sounds.PlaySound(name);
    }
};

}  // namespace ECSEngine
