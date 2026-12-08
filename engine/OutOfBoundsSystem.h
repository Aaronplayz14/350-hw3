#pragma once

#include "SystemComponents.h"

#include "Scene.h"
#include "MovementComponent.h"
#include "PhysicsComponent.h"
#include "RespawnComponent.h"

namespace ECSEngine {

//-----------------------------------------------------------------------
/**
 * @brief Returns respawnable entities to their spawn when they fall below a
 * level's lower bound.
 *
 * The design doc requires a ball that falls below the stage to reset to the
 * start of the level. Levels pass the y coordinate below which an entity is
 * considered out of bounds; screen coordinates grow downward, so an entity is
 * out of bounds when location.y is greater than that value.
 */
//-----------------------------------------------------------------------
template <typename... Components>
class OutOfBoundsSystem : public System<Components...> {
public:
    explicit OutOfBoundsSystem(float resetBelowY) : mResetBelowY(resetBelowY) {}

    const std::string& GetName() const override {
        static const std::string name("OutOfBoundsSystem");
        return name;
    }

    tSystemReturn Run(EngineView<Components...>*, SceneView<Components...>* scene) override {
        auto& entities = scene->GetEntityManager();

        for (auto it = entities.begin(); it != entities.end(); ++it) {
            if (!it->IsValid()) continue;

            const EntityID id = it->GetID();
            if (!entities.template HasComponent<RespawnComponent>(id) ||
                !entities.template HasComponent<LocationComponent>(id)) {
                continue;
            }

            auto& location = entities.template GetComponent<LocationComponent>(id);
            if (location.loc.y <= mResetBelowY) continue;

            const Point2D spawn = entities.template GetComponent<RespawnComponent>(id).loc;
            location.loc = spawn;

            if (entities.template HasComponent<MovementComponent>(id)) {
                entities.template GetComponent<MovementComponent>(id).velocity = Point2D();
            }
            if (entities.template HasComponent<CollisionComponent>(id)) {
                auto& collision = entities.template GetComponent<CollisionComponent>(id);
                collision.onGround = 0;
                collision.onCeiling = 0;
                collision.onLeftWall = 0;
                collision.onRightWall = 0;
                collision.resting = 0;
                collision.previousCollisionBox = collision.collisionBox + spawn;
            }
            if (entities.template HasComponent<PhysicsComponent>(id)) {
                entities.template GetComponent<PhysicsComponent>(id).rotation = 0.0f;
            }
        }

        return kContinue;
    }

private:
    float mResetBelowY;
};

}  // namespace ECSEngine
