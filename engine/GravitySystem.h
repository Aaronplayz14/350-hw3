#pragma once

#include "SystemComponents.h"

#include "Scene.h"

#include <algorithm>

namespace ECSEngine
{

template <typename... Components>
class GravitySystem : public System<Components...> {
public:
	const std::string & GetName() const override
	{ static std::string name("GravitySystem"); return name; }

    //-------------------------------------------------------------------
    /**
     * @brief Applies acceleration, stronger downward gravity, and the star fall-speed cap.
     * @param engine Borrowed view; gravity entities must also have MovementComponent.
     * @return kContinue. Gravity is retained at rest to check for lost floor support.
     */
    //-------------------------------------------------------------------
	tSystemReturn Run(EngineView<Components...> *, SceneView<Components...> *scene) override
	{

		EntityManager<Components...>& entities = scene->GetEntityManager();

        for (auto it = entities.begin(); it != entities.end(); ++it) {

            if (!it->IsValid()) {
                continue;
            }

            const EntityID id = it->GetID();
            if (!entities.template HasComponent<GravityComponent>(id)) {
                continue;
            }

            GravityComponent& gravityComponent = entities.template GetComponent<GravityComponent>(id);
			MovementComponent& movementComponent = entities.template GetComponent<MovementComponent>(id);

			// Increase speed while moving with gravity without changing its angle.
			Point2D acceleration = gravityComponent.acceleration;
			if (acceleration.Dot(movementComponent.velocity) > 0.0f) {
				acceleration *= 1.6f;
			}

			movementComponent.velocity += acceleration;
            if (it->GetName() == "star") {
                // Keep a small gravity step even at rest so CollisionSystem
                // verifies floor support each frame; stars fall off ledges.
                movementComponent.velocity.y = std::min(movementComponent.velocity.y, 12.0F);
            }
        }

		return kContinue;
	}

};


}
